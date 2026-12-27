#include "CinematicDirector.h"
#include "Camera/PlayerCameraManager.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/Font.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float ReturnSeconds = 0.9f;  // the flight back to the player's camera
	constexpr float BarShare = 0.115f;     // of the screen's height, each. Makes 16:9 about 2.35:1
	constexpr float CameraRadius = 14.0f;
	constexpr float FirstSkipSeconds = 0.8f;
	constexpr double ViewWidth = 130.0;    // cm to each side of the target that should be in the picture
	constexpr float FillIntensity = 2500.0f;
	constexpr double FillDistance = 320.0; // from what the camera looks at, however far away the camera is
	constexpr float BodySpeed = 5.0f;      // how fast the camera follows a falling body
	constexpr float TrackSpeed = 11.0f;    // and a jump

	/** Where the camera is at this part of the shot, from 0 to 1, seen from the ground under its target. */
	FVector PlaceAt(const FCameraShot& Shot, double Part)
	{
		FVector Place = FMath::Lerp(Shot.From, Shot.To, Part);
		if (Shot.bOrbit)
		{
			// The same angle every moment, at a distance that changes evenly.
			const double AngleFrom = FMath::Atan2(Shot.From.Y, Shot.From.X);
			const double Angle = AngleFrom + FMath::FindDeltaAngleRadians(AngleFrom, FMath::Atan2(Shot.To.Y, Shot.To.X)) * Part;
			const double Distance = FMath::Lerp(Shot.From.Size2D(), Shot.To.Size2D(), Part);
			Place = FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, Place.Z);
		}
		return Place;
	}

	FVector FindFeet(const FCameraShot& Shot, const ACharacter& Around)
	{
		FVector Feet = Around.GetActorLocation() - FVector(0.0, 0.0, Around.GetDefaultHalfHeight());
		const FName Hips(TEXT("pelvis"));
		if (Shot.bFollowBody && Around.GetMesh() && Around.GetMesh()->GetBoneIndex(Hips) != INDEX_NONE)
		{
			const FVector Body = Around.GetMesh()->GetBoneLocation(Hips);
			Feet.X = Body.X;
			Feet.Y = Body.Y;
		}
		return Feet;
	}
}

ACinematicDirector::ACinematicDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // after everyone has moved

	Fill = CreateDefaultSubobject<UPointLightComponent>(TEXT("Fill"));
	RootComponent = Fill;
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetLightColor(FLinearColor(1.0f, 0.86f, 0.7f));
	Fill->SetIntensity(FillIntensity);
	Fill->SetAttenuationRadius(700.0f);
	Fill->SetSourceRadius(30.0f);
	Fill->SetCastShadows(false);
	Fill->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UFont> FilmFont(TEXT("/Engine/EngineFonts/RobotoDistanceField.RobotoDistanceField")); // stays sharp at any size
	Font = FilmFont.Object;
}

void ACinematicDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetGameSpeed(1.0f);
	Super::EndPlay(EndPlayReason);
}

void ACinematicDirector::Play(TArray<FCameraShot> NewShots, TFunction<void()> NewOnFinished)
{
	APlayerController* Player = UGameplayStatics::GetPlayerController(this, 0);
	if (!Player || NewShots.IsEmpty())
	{
		if (NewOnFinished)
		{
			NewOnFinished();
		}
		return;
	}
	if (!Camera)
	{
		Camera = GetWorld()->SpawnActor<ACineCameraActor>();
		UCineCameraComponent* Lens = Camera->GetCineCameraComponent();
		Lens->Filmback.SensorWidth = 36.0f; // full frame, 16:9
		Lens->Filmback.SensorHeight = 20.25f;
		Lens->bConstrainAspectRatio = false; // Draw makes the bars
		Lens->SetCurrentAperture(2.8f);
	}
	if (!IsPlaying())
	{
		Player->SetIgnoreMoveInput(true);
		Player->SetIgnoreLookInput(true);
	}
	Shots = MoveTemp(NewShots);
	OnFinished = MoveTemp(NewOnFinished);
	FilmSeconds = 0.0f;
	StartShot(0);
	Player->SetViewTarget(Camera);
	Fill->SetVisibility(true);
}

bool ACinematicDirector::Skip()
{
	// The first click often only gives the window its focus, so it does not count.
	if (!IsPlaying() || Shots.Last().bHold || FilmSeconds < FirstSkipSeconds)
	{
		return false;
	}
	Finish();
	return true;
}

void ACinematicDirector::StartShot(int32 Index)
{
	Current = Index;
	ShotSeconds = 0.0f;
	NextCue = 0;
	const FCameraShot& Shot = Shots[Current];
	SetGameSpeed(Shot.Speed);
	RunCues(); // before the camera is placed, because a cue may move or turn the actors

	const ACharacter* Around = Shot.Around.Get();
	ShotFrame = FTransform::Identity;
	Tracked = FVector::ZeroVector;
	if (Around)
	{
		const FVector Feet = FindFeet(Shot, *Around);
		ShotFrame = FTransform(FRotator(0.0, Around->GetActorRotation().Yaw, 0.0), Feet);
		if (Shot.bStay)
		{
			FHitResult Ground;
			if (GetWorld()->LineTraceSingleByObjectType(Ground, Around->GetActorLocation(), Feet - FVector(0.0, 0.0, 5000.0), FCollisionObjectQueryParams(ECC_WorldStatic)))
			{
				ShotFrame.SetLocation(Ground.ImpactPoint);
			}
			Tracked = Shot.bTrack ? Feet - ShotFrame.GetLocation() : FVector::ZeroVector;
		}
		if (Shot.bAnySide)
		{
			PickFreeSide(Shot, *Around);
		}
	}
	PlaceCamera(0.0f);

	// Tells the renderer not to blend the new picture with the one before the cut.
	if (const APlayerController* Player = UGameplayStatics::GetPlayerController(this, 0))
	{
		Player->PlayerCameraManager->SetGameCameraCutThisFrame();
	}
}

void ACinematicDirector::RunCues()
{
	for (const FCameraShot& Shot = Shots[Current]; NextCue < Shot.Cues.Num() && ShotSeconds >= Shot.Cues[NextCue].At; ++NextCue)
	{
		Shot.Cues[NextCue].Do();
	}
}

void ACinematicDirector::Finish()
{
	Current = INDEX_NONE;
	Fill->SetVisibility(false);
	SetGameSpeed(1.0f);
	if (APlayerController* Player = UGameplayStatics::GetPlayerController(this, 0))
	{
		Player->ResetIgnoreInputFlags();
		Player->SetViewTargetWithBlend(Player->GetPawn(), ReturnSeconds, VTBlend_EaseInOut, 2.5f);
	}
	if (const TFunction<void()> Done = MoveTemp(OnFinished))
	{
		OnFinished = nullptr;
		Done();
	}
}

void ACinematicDirector::SetGameSpeed(float Speed)
{
	// Hands off unless a shot asked for it, because hit pauses change the speed too.
	if (Speed != 1.0f || bChangedSpeed)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, Speed);
		bChangedSpeed = Speed != 1.0f;
	}
}

void ACinematicDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Undoes slow motion. Measured from the game's own frame time, so after a hitch the camera is still in step with the actors.
	const float RealSeconds = DeltaSeconds / FMath::Max(UGameplayStatics::GetGlobalTimeDilation(this), 0.01f);
	Clock += RealSeconds;
	Shake = FMath::Max(Shake - RealSeconds * 1.8f, 0.0f);
	Bars = FMath::FInterpConstantTo(Bars, IsPlaying() ? 1.0f : 0.0f, RealSeconds, 2.2f);
	if (!IsPlaying())
	{
		return;
	}

	ShotSeconds += RealSeconds;
	FilmSeconds += RealSeconds;
	RunCues();
	if (ShotSeconds >= Shots[Current].Seconds && !Shots[Current].bHold)
	{
		if (!Shots.IsValidIndex(Current + 1))
		{
			Finish();
			return;
		}
		StartShot(Current + 1);
		return;
	}
	PlaceCamera(RealSeconds);
}

void ACinematicDirector::PickFreeSide(const FCameraShot& Shot, const ACharacter& Around)
{
	const FTransform Planned = ShotFrame;
	int32 Fewest = MAX_int32;
	for (const double Turn : { 0.0, 30.0, -30.0, 60.0, -60.0, 90.0, -90.0, 135.0, -135.0, 180.0 })
	{
		for (const double Side : { 1.0, -1.0 })
		{
			const FTransform Frame(FRotator(0.0, Planned.Rotator().Yaw + Turn, 0.0), Planned.GetLocation(), FVector(1.0, Side, 1.0));
			const int32 Blocked = CountBlockedViews(Shot, Frame, Around);
			if (Blocked < Fewest)
			{
				Fewest = Blocked;
				ShotFrame = Frame;
			}
			if (Blocked == 0)
			{
				return;
			}
		}
	}
}

int32 ACinematicDirector::CountBlockedViews(const FCameraShot& Shot, const FTransform& Frame, const ACharacter& Around) const
{
	// Walls, and everybody else who is still on their feet.
	FCollisionObjectQueryParams Things(ECC_WorldStatic);
	Things.AddObjectTypesToQuery(ECC_Pawn);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(FilmView), false, &Around);
	int32 Blocked = 0;
	for (const double Part : { 0.0, 0.5, 1.0 })
	{
		const FVector Place = Frame.TransformPosition(PlaceAt(Shot, Part));
		const FVector Look = Frame.TransformPosition(FMath::Lerp(Shot.LookFrom, Shot.LookTo, Part));
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Look - Place).GetSafeNormal() * ViewWidth;
		for (const double Offset : { -1.0, 0.0, 1.0 })
		{
			FHitResult Hit;
			Blocked += GetWorld()->LineTraceSingleByObjectType(Hit, Look + Side * Offset, Place, Things, Params) ? 1 : 0;
		}
		Blocked += GetWorld()->OverlapAnyTestByObjectType(Place, FQuat::Identity, Things, FCollisionShape::MakeSphere(CameraRadius * 2.0f), Params) ? 3 : 0;
	}
	return Blocked;
}

void ACinematicDirector::PlaceCamera(float RealSeconds)
{
	const FCameraShot& Shot = Shots[Current];
	const ACharacter* Around = Shot.Around.Get();
	if (Around)
	{
		const FVector Feet = FindFeet(Shot, *Around);
		if (Shot.bTrack)
		{
			Tracked = FMath::VInterpTo(Tracked, Feet - ShotFrame.GetLocation(), RealSeconds, TrackSpeed);
		}
		else if (!Shot.bStay)
		{
			ShotFrame.SetLocation(Shot.bFollowBody ? FMath::VInterpTo(ShotFrame.GetLocation(), Feet, RealSeconds, BodySpeed) : Feet);
		}
	}

	const float Part = FMath::Clamp(ShotSeconds / Shot.Seconds, 0.0f, 1.0f);
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Part, 1.4f);
	const FVector Look = ShotFrame.TransformPosition(FMath::Lerp(Shot.LookFrom, Shot.LookTo, Eased)) + Tracked;
	FVector Place = ShotFrame.TransformPosition(PlaceAt(Shot, Eased));

	// A shot around a fighter can happen anywhere, so stop in front of walls.
	FHitResult Hit;
	if (Around && !Shot.bStay && GetWorld()->SweepSingleByObjectType(Hit, Look, Place, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(CameraRadius)) && !Hit.bStartPenetrating)
	{
		Place = Hit.Location;
	}

	// A hand on the camera. Less with long lenses, which show every tremor.
	const float Lens = FMath::Lerp(Shot.LensFrom, Shot.LensTo, Eased);
	const float Time = Clock * 0.7f;
	const float Tremor = 16.0f / Lens;
	FRotator Turn = (Look - Place).Rotation();
	Turn.Pitch += FMath::PerlinNoise1D(Time) * Tremor;
	Turn.Yaw += FMath::PerlinNoise1D(Time + 50.0f) * Tremor;
	const float Jolt = Shake * Shake * 60.0f / Lens;
	Turn += FRotator(Jolt * FMath::PerlinNoise1D(Clock * 24.0f), Jolt * FMath::PerlinNoise1D(Clock * 24.0f + 40.0f), Jolt * FMath::PerlinNoise1D(Clock * 24.0f + 80.0f));

	Camera->SetActorLocationAndRotation(Place, Turn);
	SetActorLocation(Look + (Place - Look).GetClampedToMaxSize(FillDistance) + Turn.RotateVector(FVector(0.0, 70.0, 50.0)));
	UCineCameraComponent* CameraLens = Camera->GetCineCameraComponent();
	CameraLens->SetCurrentFocalLength(Lens);
	CameraLens->FocusSettings.FocusMethod = ECameraFocusMethod::Manual;
	CameraLens->FocusSettings.ManualFocusDistance = static_cast<float>(FVector::Dist(Place, Look));
}

// ---------------------------------------------------------------- bars and words

void ACinematicDirector::Draw(AHUD& Hud, float Width, float Height) const
{
	if (Bars <= 0.0f)
	{
		return;
	}
	if (IsPlaying())
	{
		const FCameraShot& Shot = Shots[Current];
		if (Shot.bFadeIn && ShotSeconds < 1.2f)
		{
			Hud.DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 1.0f - ShotSeconds / 1.2f), 0.0f, 0.0f, Width, Height);
		}
		if (!Shot.Title.IsEmpty())
		{
			// Fades in late and out early, so the words never sit on a cut.
			const float Shown = FMath::Clamp((ShotSeconds - 0.25f) / 0.35f, 0.0f, 1.0f) * FMath::Clamp((Shot.Seconds - ShotSeconds) / 0.3f, 0.0f, 1.0f);
			const float Drift = ShotSeconds * Width * 0.006f;
			const float Y = Height * 0.7f;
			DrawTitle(Hud, Shot.Title, FLinearColor(0.93f, 0.9f, 0.82f, Shown), Width * 0.5f + Drift, Y, Height * 0.075f);
			const float Line = Width * 0.11f * Shown;
			Hud.DrawRect(FLinearColor(0.7f, 0.06f, 0.05f, Shown), Width * 0.5f - Line, Y + Height * 0.052f, Line * 2.0f, FMath::Max(Height * 0.003f, 2.0f));
			DrawTitle(Hud, Shot.Subtitle, FLinearColor(0.93f, 0.9f, 0.82f, Shown), Width * 0.5f - Drift, Y + Height * 0.085f, Height * 0.026f);
		}
	}

	const float Bar = FMath::InterpEaseInOut(0.0f, 1.0f, Bars, 2.0f) * BarShare * Height;
	Hud.DrawRect(FLinearColor::Black, 0.0f, 0.0f, Width, Bar);
	Hud.DrawRect(FLinearColor::Black, 0.0f, Height - Bar, Width, Bar + 1.0f);
	if (IsPlaying() && !Shots.Last().bHold)
	{
		DrawTitle(Hud, TEXT("Space or click to skip"), FLinearColor(1.0f, 1.0f, 1.0f, 0.45f * Bars), Width * 0.5f, Height - Bar * 0.5f, Height * 0.02f);
	}
}

void ACinematicDirector::DrawTitle(AHUD& Hud, const FString& Words, const FLinearColor& Color, float X, float Y, float Height, float Align) const
{
	if (Words.IsEmpty() || Color.A <= 0.0f)
	{
		return;
	}
	float Wide = 0.0f;
	float High = 0.0f;
	Hud.GetTextSize(Words, Wide, High, Font, 1.0f);
	const float Scale = Height / FMath::Max(High, 1.0f);
	const float Left = X - Wide * Scale * Align;
	const float Top = Y - Height * 0.5f;
	const float Shadow = FMath::Max(Height * 0.04f, 2.0f); // small words need it most, against a bright sky
	Hud.DrawText(Words, FLinearColor(0.0f, 0.0f, 0.0f, Color.A * 0.85f), Left + Shadow, Top + Shadow, Font, Scale);
	Hud.DrawText(Words, Color, Left, Top, Font, Scale);
}
