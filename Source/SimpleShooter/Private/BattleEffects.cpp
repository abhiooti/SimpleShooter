#include "BattleEffects.h"
#include "GameSounds.h"
#include "SpriteLayerComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr int32 MaxCasings = 60;
	constexpr int32 MaxLights = 6;
	constexpr int32 MaxMarks = 70;
	constexpr double FallAcceleration = 980.0;
	constexpr double TracerSpeed = 42000.0; // cm/s. Slower than a real bullet, or no frame would ever show it
	constexpr float CasingSeconds = 12.0f;

	UMaterialInterface* LoadLook(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name));
	}

	/** Bullets ring on these props. Everything else is concrete. */
	bool IsSteel(const FHitResult& Hit)
	{
		const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Hit.GetComponent());
		const FString Name = Mesh && Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->GetName() : FString();
		for (const TCHAR* Steel : { TEXT("SM_Barrel"), TEXT("SM_Container"), TEXT("SM_Crate"), TEXT("SM_Generator"), TEXT("SM_LampPost") })
		{
			if (Name == Steel)
			{
				return true;
			}
		}
		return false;
	}

	FVector Scatter(const FVector& Along, double Degrees)
	{
		return FMath::VRandCone(Along, FMath::DegreesToRadians(Degrees));
	}
}

ABattleEffects::ABattleEffects()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	const auto AddLayer = [this](const TCHAR* Name)
	{
		USpriteLayerComponent* Layer = CreateDefaultSubobject<USpriteLayerComponent>(Name);
		Layer->SetupAttachment(RootComponent);
		return Layer;
	};
	Flashes = AddLayer(TEXT("Flashes"));
	Smoke = AddLayer(TEXT("Smoke"));
	Dust = AddLayer(TEXT("Dust"));
	Sparks = AddLayer(TEXT("Sparks"));
	Chips = AddLayer(TEXT("Chips"));
	BloodSpray = AddLayer(TEXT("BloodSpray"));
	BloodMist = AddLayer(TEXT("BloodMist"));
	BloodDrops = AddLayer(TEXT("BloodDrops"));

	CasingMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("CasingMesh"));
	CasingMesh->SetupAttachment(RootComponent);
	CasingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CasingMesh->SetCanEverAffectNavigation(false);

	for (int32 Index = 0; Index < MaxLights; ++Index)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Light_%d"), Index));
		Light->SetupAttachment(RootComponent);
		Light->SetLightColor(FLinearColor(1.0f, 0.62f, 0.3f));
		Light->SetIntensity(0.0f);
		Light->SetCastShadows(false);
		Lights.Add(Light);
	}
}

ABattleEffects* ABattleEffects::Get(const UObject* World)
{
	for (TActorIterator<ABattleEffects> Effects(World->GetWorld()); Effects; ++Effects)
	{
		return *Effects;
	}
	return nullptr;
}

void ABattleEffects::BeginPlay()
{
	Super::BeginPlay();

	Flashes->SetUp(TEXT("MI_Flash"), 4, ESpriteFacing::Camera, 60);
	Smoke->SetUp(TEXT("MI_Smoke"), 8, ESpriteFacing::Camera, 220);
	Dust->SetUp(TEXT("MI_DustPuff"), 8, ESpriteFacing::Camera, 260);
	Sparks->SetUp(TEXT("MI_Spark"), 1, ESpriteFacing::Flight, 400);
	Chips->SetUp(TEXT("MI_Chip"), 4, ESpriteFacing::Camera, 300);
	BloodSpray->SetUp(TEXT("MI_BloodSpray"), 8, ESpriteFacing::Camera, 40);
	BloodMist->SetUp(TEXT("MI_BloodMist"), 8, ESpriteFacing::Camera, 80);
	BloodDrops->SetUp(TEXT("MI_BloodDrop"), 1, ESpriteFacing::Flight, 300);
	HoleLook = LoadLook(TEXT("MI_BulletHole"));
	SplatLook = LoadLook(TEXT("MI_BloodSplat"));

	// Unreal shows the first mark in the picture as a black square for one frame. So there is always one already, which nobody can see.
	Unseen = MakeMark();
	Unseen->DecalSize = FVector(5.0);
	Unseen->SetDecalMaterial(HoleLook);
	if (UMaterialInstanceDynamic* Own = Unseen->CreateDynamicMaterialInstance())
	{
		Own->SetScalarParameterValue(TEXT("Strength"), 0.0f);
	}

	CasingMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	CasingMesh->SetMaterial(0, LoadLook(TEXT("MI_Brass")));
	TArray<FTransform> Hidden;
	Hidden.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), MaxCasings);
	CasingMesh->AddInstances(Hidden, false, true);
	Casings.SetNum(MaxCasings);
	for (FCasing& Casing : Casings)
	{
		Casing.Age = CasingSeconds;
	}
}

void ABattleEffects::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	for (UPointLightComponent* Light : Lights)
	{
		Light->SetIntensity(Light->Intensity > 1.0f ? Light->Intensity * FMath::Exp(-42.0f * DeltaSeconds) : 0.0f);
	}
	UpdateCasings(DeltaSeconds);
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Unseen->SetWorldLocation(Camera->GetCameraLocation() + Camera->GetCameraRotation().Vector() * 120.0);
	}
}

void ABattleEffects::Flash(const FVector& At, float Intensity, float Radius)
{
	UPointLightComponent* Light = Lights[NextLight];
	NextLight = (NextLight + 1) % Lights.Num();
	Light->SetWorldLocation(At);
	Light->SetAttenuationRadius(Radius);
	Light->SetIntensity(Intensity);
}

// ---------------------------------------------------------------- the gun

void ABattleEffects::ShowShot(const FVector& Muzzle, const FVector& Along)
{
	// The gas burns for about three frames, in a different shape every time. It is widest right at the barrel.
	struct FBurst
	{
		double Ahead;
		double Size;
		float Glow;
	};
	for (const FBurst& Burst : { FBurst{ 6.0, 46.0, 16.0f }, FBurst{ 22.0, 34.0, 13.0f }, FBurst{ 38.0, 21.0, 10.0f } })
	{
		FSprite Fire;
		Fire.At = Muzzle + Along * Burst.Ahead;
		Fire.Size = FVector2D(Burst.Size * FMath::FRandRange(0.75, 1.25));
		Fire.EndSize = Fire.Size * 1.25;
		Fire.Roll = FMath::FRandRange(0.0f, 360.0f);
		Fire.FirstFrame = Fire.LastFrame = static_cast<float>(FMath::RandHelper(16));
		Fire.Life = 0.05f;
		Fire.FadeOut = 0.4f;
		Fire.Glow = Burst.Glow;
		Flashes->Add(Fire);
	}
	Flash(Muzzle + Along * 12.0, 24000.0f, 900.0f);

	// Smoke shoots out, stops at once and hangs in the air.
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FSprite Puff;
		Puff.At = Muzzle + Along * (4.0 + 7.0 * Index);
		Puff.Velocity = Scatter(Along, 14.0) * FMath::FRandRange(90.0, 330.0) + FVector(0.0, 0.0, 10.0);
		Puff.Gravity = -14.0;
		Puff.Drag = 4.5;
		Puff.Size = FVector2D(9.0);
		Puff.EndSize = FVector2D(FMath::FRandRange(40.0, 70.0));
		Puff.Roll = FMath::FRandRange(0.0f, 360.0f);
		Puff.RollSpeed = FMath::FRandRange(-25.0f, 25.0f);
		Puff.FirstFrame = FMath::FRandRange(6.0f, 14.0f);
		Puff.LastFrame = 58.0f;
		Puff.Life = FMath::FRandRange(0.7f, 1.3f);
		Puff.FadeIn = 0.06f;
		Puff.FadeOut = 0.85f;
		Puff.Color.A = 0.2f;
		Puff.bMirror = FMath::RandBool();
		Smoke->Add(Puff);
	}

	for (int32 Index = FMath::RandRange(1, 4); Index > 0; --Index) // unburnt powder
	{
		FSprite Spark;
		Spark.At = Muzzle;
		Spark.Velocity = Scatter(Along, 16.0) * FMath::FRandRange(700.0, 1900.0);
		Spark.Gravity = FallAcceleration;
		Spark.Drag = 6.0;
		Spark.Size = Spark.EndSize = FVector2D(0.5, 0.5);
		Spark.Stretch = 0.012f;
		Spark.Life = FMath::FRandRange(0.05f, 0.14f);
		Spark.Glow = 26.0f;
		Sparks->Add(Spark);
	}
}

void ABattleEffects::ShowTracer(const FVector& From, const FVector& To)
{
	const FVector Path = To - From;
	const double Distance = Path.Size();
	if (Distance < 400.0)
	{
		return;
	}
	FSprite Tracer;
	Tracer.At = From + Path / Distance * 60.0;
	Tracer.Velocity = Path / Distance * TracerSpeed;
	Tracer.Size = Tracer.EndSize = FVector2D(1.5, 1.0);
	Tracer.Stretch = 0.011f;
	Tracer.Life = static_cast<float>(Distance / TracerSpeed);
	Tracer.FadeOut = 0.0f;
	Tracer.Glow = 14.0f;
	Tracer.Color = FLinearColor(1.0f, 0.85f, 0.7f, 0.8f);
	Sparks->Add(Tracer);
}

void ABattleEffects::ThrowCasing(const FVector& From, const FVector& Out, const FVector& GunVelocity)
{
	FCasing& Casing = Casings[NextCasing];
	NextCasing = (NextCasing + 1) % Casings.Num();
	Casing = FCasing();
	Casing.At = From;
	Casing.Velocity = GunVelocity + Scatter((Out + FVector(0.0, 0.0, 0.55)).GetSafeNormal(), 10.0) * FMath::FRandRange(230.0, 330.0);
	Casing.Turn = Out.Rotation();
	Casing.Spin = FRotator(FMath::FRandRange(500.0, 1500.0), FMath::FRandRange(-900.0, 900.0), 0.0);
	FHitResult Ground;
	GetWorld()->LineTraceSingleByObjectType(Ground, From + Out * 70.0, From + Out * 70.0 - FVector(0.0, 0.0, 1000.0), FCollisionObjectQueryParams(ECC_WorldStatic));
	Casing.Floor = Ground.bBlockingHit ? Ground.ImpactPoint.Z + 0.6 : From.Z - 1000.0;
}

void ABattleEffects::UpdateCasings(float DeltaSeconds)
{
	TArray<FTransform> Places;
	Places.Reserve(Casings.Num());
	for (FCasing& Casing : Casings)
	{
		Casing.Age += DeltaSeconds;
		const bool bLying = Casing.Bounces > 3;
		if (Casing.Age < CasingSeconds && !bLying)
		{
			Casing.Velocity.Z -= FallAcceleration * DeltaSeconds;
			Casing.At += Casing.Velocity * DeltaSeconds;
			Casing.Turn += Casing.Spin * DeltaSeconds;
			if (Casing.At.Z < Casing.Floor && Casing.Velocity.Z < 0.0)
			{
				Casing.At.Z = Casing.Floor;
				Casing.Velocity *= FVector(0.55, 0.55, -0.38);
				Casing.Spin *= 0.5;
				if (Casing.Bounces++ == 0)
				{
					GameSounds::PlayAt(this, TEXT("Casing"), Casing.At);
				}
				if (Casing.Bounces > 3)
				{
					Casing.Turn.Pitch = 0.0; // flat on the ground
				}
			}
		}
		// The engine's cylinder is 100 cm wide and high, and stands upright.
		const double Shown = Casing.Age < CasingSeconds ? 1.0 : 0.0;
		Places.Emplace(Casing.Turn.Quaternion() * FQuat(FVector::YAxisVector, UE_HALF_PI), Casing.At, FVector(0.011, 0.011, 0.039) * Shown);
	}
	CasingMesh->BatchUpdateInstancesTransforms(0, Places, true, true, true);
}

// ---------------------------------------------------------------- what is hit

void ABattleEffects::ShowHit(const FHitResult& Hit, const FVector& Along)
{
	if (Cast<APawn>(Hit.GetActor()))
	{
		HitBody(Hit, Along);
	}
	else if (IsSteel(Hit))
	{
		HitSteel(Hit, Along);
	}
	else
	{
		HitStone(Hit);
	}
}

void ABattleEffects::HitBody(const FHitResult& Hit, const FVector& Along)
{
	const FVector At = Hit.ImpactPoint + Along * 12.0; // the capsule is wider than the body
	GameSounds::PlayAt(this, TEXT("HitBody"), At);

	// A red haze where it goes in, and a spray on the far side.
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FSprite Mist;
		Mist.At = At + Along * 14.0 * Index;
		Mist.Velocity = Scatter(Index == 0 ? -Along : Along, 25.0) * FMath::FRandRange(60.0, 240.0);
		Mist.Gravity = 60.0;
		Mist.Drag = 5.0;
		Mist.Size = FVector2D(8.0);
		Mist.EndSize = FVector2D(FMath::FRandRange(34.0, 58.0));
		Mist.Roll = FMath::FRandRange(0.0f, 360.0f);
		Mist.FirstFrame = 8.0f;
		Mist.LastFrame = 50.0f;
		Mist.Life = FMath::FRandRange(0.35f, 0.6f);
		Mist.FadeOut = 0.9f;
		Mist.Color.A = 0.42f;
		BloodMist->Add(Mist);
	}

	FSprite Spray;
	Spray.At = At + Along * 26.0;
	Spray.Velocity = Along * 60.0;
	Spray.Axis = (Along + FVector(0.0, 0.0, 0.35)).GetSafeNormal();
	Spray.Size = FVector2D(55.0);
	Spray.EndSize = FVector2D(105.0);
	Spray.Roll = FMath::FRandRange(-20.0f, 20.0f);
	Spray.FirstFrame = 2.0f;
	Spray.LastFrame = 34.0f;
	Spray.Life = 0.42f;
	Spray.FadeOut = 0.35f;
	Spray.bMirror = FMath::RandBool();
	BloodSpray->Add(Spray);

	for (int32 Index = FMath::RandRange(8, 16); Index > 0; --Index)
	{
		FSprite Drop;
		Drop.At = At + Along * 14.0;
		Drop.Velocity = Scatter(FMath::RandHelper(4) == 0 ? -Along : Along, 32.0) * FMath::FRandRange(120.0, 520.0) + FVector(0.0, 0.0, 70.0);
		Drop.Gravity = FallAcceleration;
		Drop.Drag = 0.6;
		const double Thick = FMath::FRandRange(0.35, 1.1);
		Drop.Size = Drop.EndSize = FVector2D(Thick, Thick * 1.3);
		Drop.Stretch = 0.009f;
		Drop.Life = FMath::FRandRange(0.35f, 0.75f);
		Drop.FadeOut = 0.1f;
		BloodDrops->Add(Drop);
	}

	// The marks behind the body: on the wall if there is one, or on the ground.
	const FVector Down = (Along + FVector(0.0, 0.0, -FMath::FRandRange(0.5, 1.4))).GetSafeNormal();
	FHitResult Behind;
	if (GetWorld()->LineTraceSingleByObjectType(Behind, At, At + Down * 320.0, FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		AddMark(SplatLook, Behind.ImpactPoint, Behind.ImpactNormal, FMath::FRandRange(28.0, 60.0));
	}
}

void ABattleEffects::HitSteel(const FHitResult& Hit, const FVector& Along)
{
	const FVector At = Hit.ImpactPoint;
	const FVector Away = (Along.MirrorByVector(Hit.ImpactNormal) + Hit.ImpactNormal).GetSafeNormal();
	GameSounds::PlayAt(this, TEXT("HitMetal"), At);

	for (int32 Index = FMath::RandRange(12, 24); Index > 0; --Index)
	{
		FSprite Spark;
		Spark.At = At + Hit.ImpactNormal;
		// Most are slow and a few are very fast, as when real steel is struck.
		Spark.Velocity = Scatter(Away, 48.0) * (110.0 + 1100.0 * FMath::Pow(FMath::FRand(), 2.5));
		Spark.Gravity = FallAcceleration;
		Spark.Drag = 1.6;
		Spark.Bounce = 0.4;
		Spark.Floor = At.Z - 400.0;
		Spark.Size = Spark.EndSize = FVector2D(FMath::FRandRange(0.3, 0.75), 0.6);
		Spark.Stretch = 0.016f;
		Spark.Life = FMath::FRandRange(0.12f, 0.55f);
		Spark.FadeOut = 0.6f;
		Spark.Glow = FMath::FRandRange(18.0f, 46.0f);
		Spark.Color = FMath::Lerp(FLinearColor(1.0f, 0.5f, 0.2f), FLinearColor(1.0f, 0.88f, 0.7f), FMath::FRand());
		Sparks->Add(Spark);
	}
	FSprite Fire; // the point where it strikes
	Fire.At = At + Hit.ImpactNormal * 2.0;
	Fire.Size = Fire.EndSize = FVector2D(FMath::FRandRange(9.0, 15.0));
	Fire.Roll = FMath::FRandRange(0.0f, 360.0f);
	Fire.FirstFrame = Fire.LastFrame = static_cast<float>(FMath::RandHelper(16));
	Fire.Life = 0.045f;
	Fire.Glow = 14.0f;
	Flashes->Add(Fire);
	Flash(At + Hit.ImpactNormal * 10.0, 3500.0f, 260.0f);

	FSprite Puff;
	Puff.At = At + Hit.ImpactNormal * 3.0;
	Puff.Velocity = Hit.ImpactNormal * 60.0;
	Puff.Gravity = -10.0;
	Puff.Drag = 4.0;
	Puff.Size = FVector2D(5.0);
	Puff.EndSize = FVector2D(30.0);
	Puff.Roll = FMath::FRandRange(0.0f, 360.0f);
	Puff.FirstFrame = 10.0f;
	Puff.LastFrame = 55.0f;
	Puff.Life = 0.8f;
	Puff.FadeOut = 0.9f;
	Puff.Color.A = 0.25f;
	Smoke->Add(Puff);
	AddMark(HoleLook, At, Hit.ImpactNormal, FMath::FRandRange(8.0, 11.0));
}

void ABattleEffects::HitStone(const FHitResult& Hit)
{
	const FVector At = Hit.ImpactPoint;
	GameSounds::PlayAt(this, TEXT("HitGround"), At);

	// A fast narrow jet first, then a cloud that stays.
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const bool bJet = Index < 2;
		FSprite Puff;
		Puff.At = At + Hit.ImpactNormal * 2.0;
		Puff.Velocity = Scatter(Hit.ImpactNormal, bJet ? 9.0 : 32.0) * (bJet ? FMath::FRandRange(260.0, 460.0) : FMath::FRandRange(50.0, 130.0));
		Puff.Axis = Hit.ImpactNormal;
		Puff.Gravity = bJet ? 120.0 : 12.0;
		Puff.Drag = 5.0;
		Puff.Size = bJet ? FVector2D(5.0, 14.0) : FVector2D(10.0);
		Puff.EndSize = bJet ? FVector2D(26.0, 62.0) : FVector2D(FMath::FRandRange(50.0, 85.0));
		Puff.Roll = bJet ? 0.0f : FMath::FRandRange(-60.0f, 60.0f);
		Puff.FirstFrame = bJet ? 2.0f : 10.0f;
		Puff.LastFrame = bJet ? 34.0f : 60.0f;
		Puff.Life = bJet ? 0.4f : FMath::FRandRange(0.9f, 1.6f);
		Puff.FadeOut = 0.85f;
		Puff.Color.A = bJet ? 0.75f : 0.5f;
		Puff.bMirror = FMath::RandBool();
		Dust->Add(Puff);
	}
	for (int32 Index = FMath::RandRange(7, 14); Index > 0; --Index)
	{
		FSprite Chip;
		Chip.At = At + Hit.ImpactNormal * 2.0;
		Chip.Velocity = Scatter(Hit.ImpactNormal, 42.0) * FMath::FRandRange(90.0, 420.0);
		Chip.Gravity = FallAcceleration;
		Chip.Bounce = 0.3;
		Chip.Floor = At.Z - (Hit.ImpactNormal.Z > 0.7 ? 0.0 : 300.0);
		Chip.Size = Chip.EndSize = FVector2D(0.6 + 2.6 * FMath::Pow(FMath::FRand(), 3.0));
		Chip.Roll = FMath::FRandRange(0.0f, 360.0f);
		Chip.RollSpeed = FMath::FRandRange(-900.0f, 900.0f);
		Chip.FirstFrame = Chip.LastFrame = static_cast<float>(FMath::RandHelper(16));
		Chip.Life = FMath::FRandRange(0.5f, 1.1f);
		Chip.FadeOut = 0.15f;
		Chips->Add(Chip);
	}
	AddMark(HoleLook, At, Hit.ImpactNormal, FMath::FRandRange(11.0, 16.0));
}

UDecalComponent* ABattleEffects::MakeMark()
{
	UDecalComponent* Made = NewObject<UDecalComponent>(this);
	Made->SetupAttachment(RootComponent);
	Made->SetUsingAbsoluteLocation(true);
	Made->SetUsingAbsoluteRotation(true);
	Made->RegisterComponent();
	return Made;
}

void ABattleEffects::AddMark(UMaterialInterface* Look, const FVector& At, const FVector& Normal, double Size)
{
	if (!Look)
	{
		return;
	}
	if (Marks.Num() < MaxMarks)
	{
		Marks.Add(MakeMark());
	}
	UDecalComponent* Mark = Marks[NextMark % Marks.Num()];
	NextMark = (NextMark + 1) % MaxMarks;

	// A decal shines along its own X axis, and a random turn hides that there are only four pictures.
	FRotator Turn = (-Normal).Rotation();
	Turn.Roll = FMath::FRandRange(0.0, 360.0);
	Mark->DecalSize = FVector(6.0, Size, Size);
	Mark->SetDecalMaterial(Look);
	if (UMaterialInstanceDynamic* Own = Mark->CreateDynamicMaterialInstance())
	{
		Own->SetScalarParameterValue(TEXT("Cell"), static_cast<float>(FMath::RandHelper(4)));
	}
	Mark->SetWorldLocationAndRotation(At, Turn);
	Mark->SetFadeScreenSize(0.002f);
	Mark->MarkRenderStateDirty();
}

// ---------------------------------------------------------------- the ground

void ABattleEffects::ShowStep(const FVector& Foot, float Strength)
{
	FSprite Puff;
	Puff.At = Foot + FVector(0.0, 0.0, 4.0);
	Puff.Velocity = FVector(FMath::FRandRange(-20.0, 20.0), FMath::FRandRange(-20.0, 20.0), 14.0);
	Puff.Drag = 2.5;
	Puff.Size = FVector2D(9.0);
	Puff.EndSize = FVector2D(FMath::FRandRange(30.0, 48.0), 26.0);
	Puff.FirstFrame = 14.0f;
	Puff.LastFrame = 60.0f;
	Puff.Life = FMath::FRandRange(0.6f, 1.0f);
	Puff.FadeIn = 0.1f;
	Puff.FadeOut = 0.8f;
	Puff.Color.A = 0.16f * Strength;
	Puff.bMirror = FMath::RandBool();
	Dust->Add(Puff);
}

void ABattleEffects::ShowDustRing(const FVector& Ground, double Radius, int32 Count, double Speed)
{
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Out = FRotator(0.0, 360.0 * (Index + FMath::FRand()) / Count, 0.0).Vector();
		FSprite Puff;
		Puff.At = Ground + Out * Radius * FMath::FRandRange(0.5, 1.1) + FVector(0.0, 0.0, 14.0);
		Puff.Velocity = Out * Speed * FMath::FRandRange(0.5, 1.0) + FVector(0.0, 0.0, 30.0);
		Puff.Gravity = -8.0;
		Puff.Drag = 2.6;
		Puff.Size = FVector2D(30.0);
		Puff.EndSize = FVector2D(FMath::FRandRange(120.0, 210.0), FMath::FRandRange(80.0, 130.0));
		Puff.RollSpeed = FMath::FRandRange(-12.0f, 12.0f);
		Puff.FirstFrame = FMath::FRandRange(6.0f, 14.0f);
		Puff.LastFrame = 60.0f;
		Puff.Life = FMath::FRandRange(1.1f, 2.2f);
		Puff.FadeIn = 0.08f;
		Puff.FadeOut = 0.8f;
		Puff.Color.A = 0.4f;
		Puff.bMirror = FMath::RandBool();
		Dust->Add(Puff);
	}
}
