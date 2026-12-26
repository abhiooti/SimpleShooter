#include "CinematicDirector.h"
#include "Camera/PlayerCameraManager.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Font.h"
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
	constexpr float FillIntensity = 2500.0f;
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
	const ACharacter* Around = Shot.Around.Get();
	ShotFrame = Around ? FTransform(FRotator(0.0, Around->GetActorRotation().Yaw, 0.0)) : FTransform::Identity;
	SetGameSpeed(Shot.Speed);
	RunCues();
	PlaceCamera();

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
	PlaceCamera();
}

void ACinematicDirector::PlaceCamera()
{
	const FCameraShot& Shot = Shots[Current];
	const ACharacter* Around = Shot.Around.Get();
	if (Around)
	{
		ShotFrame.SetLocation(Around->GetActorLocation() - FVector(0.0, 0.0, Around->GetDefaultHalfHeight()));
	}

	const float Part = FMath::Clamp(ShotSeconds / Shot.Seconds, 0.0f, 1.0f);
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Part, 1.4f);
	const FVector Look = ShotFrame.TransformPosition(FMath::Lerp(Shot.LookFrom, Shot.LookTo, Eased));
	FVector Place = FMath::Lerp(Shot.From, Shot.To, Eased);
	if (Shot.bOrbit)
	{
		// The same angle every moment, at a distance that changes evenly.
		const double AngleFrom = FMath::Atan2(Shot.From.Y, Shot.From.X);
		const double Angle = AngleFrom + FMath::FindDeltaAngleRadians(AngleFrom, FMath::Atan2(Shot.To.Y, Shot.To.X)) * Eased;
		const double Distance = FMath::Lerp(Shot.From.Size2D(), Shot.To.Size2D(), static_cast<double>(Eased));
		Place = FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, Place.Z);
	}
	Place = ShotFrame.TransformPosition(Place);

	// A shot around a fighter can happen anywhere, so stop in front of walls.
	FHitResult Hit;
	if (Around && GetWorld()->SweepSingleByObjectType(Hit, Look, Place, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(CameraRadius)) && !Hit.bStartPenetrating)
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
	SetActorLocation(Place + Turn.RotateVector(FVector(0.0, 70.0, 50.0)));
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
			DrawTitle(Hud, Shot.Subtitle, FLinearColor(0.8f, 0.77f, 0.7f, Shown * 0.9f), Width * 0.5f - Drift, Y + Height * 0.085f, Height * 0.026f);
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

void ACinematicDirector::DrawTitle(AHUD& Hud, const FString& Words, const FLinearColor& Color, float X, float Y, float Height) const
{
	if (Words.IsEmpty() || Color.A <= 0.0f)
	{
		return;
	}
	float Wide = 0.0f;
	float High = 0.0f;
	Hud.GetTextSize(Words, Wide, High, Font, 1.0f);
	const float Scale = Height / FMath::Max(High, 1.0f);
	const float Left = X - Wide * Scale * 0.5f;
	const float Top = Y - Height * 0.5f;
	const float Shadow = FMath::Max(Height * 0.04f, 1.0f);
	Hud.DrawText(Words, FLinearColor(0.0f, 0.0f, 0.0f, Color.A * 0.7f), Left + Shadow, Top + Shadow, Font, Scale);
	Hud.DrawText(Words, Color, Left, Top, Font, Scale);
}
