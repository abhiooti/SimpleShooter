#include "Dropship.h"
#include "BattleEffects.h"
#include "GameSounds.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

ADropship::ADropship()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Hull = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	Hull->SetupAttachment(RootComponent);
	Hull->SetRelativeRotation(FRotator(0.0, -90.0, 0.0)); // the nose is modelled along +Y
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hull->SetCanEverAffectNavigation(false);

	Rope = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rope"));
	Rope->SetupAttachment(RootComponent);
	Rope->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rope->SetCanEverAffectNavigation(false);
	Rope->SetVisibility(false);

	Beam = CreateDefaultSubobject<USpotLightComponent>(TEXT("Beam"));
	Beam->SetupAttachment(RootComponent);
	Beam->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -120.0), FRotator(-90.0, 0.0, 0.0));
	Beam->SetLightColor(FLinearColor(1.0f, 0.85f, 0.65f));
	Beam->SetIntensity(90000.0f);
	Beam->SetAttenuationRadius(1800.0f);
	Beam->SetInnerConeAngle(8.0f);
	Beam->SetOuterConeAngle(22.0f);
	Beam->SetVolumetricScatteringIntensity(4.0f);

	Engines = CreateDefaultSubobject<UPointLightComponent>(TEXT("Engines"));
	Engines->SetupAttachment(RootComponent);
	Engines->SetRelativeLocation(FVector(0.0, 0.0, -160.0));
	Engines->SetLightColor(FLinearColor(1.0f, 0.62f, 0.35f));
	Engines->SetIntensity(30000.0f);
	Engines->SetAttenuationRadius(1200.0f);
	Engines->SetCastShadows(false);
}

ADropship* ADropship::Spawn(UWorld& World, const FVector& From, const FVector& Hover, const FVector& To, float HoverSeconds)
{
	ADropship* Ship = World.SpawnActor<ADropship>(From, (Hover - From).GetSafeNormal2D().Rotation());
	if (Ship)
	{
		Ship->Hull->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Props/SM_Dropship.SM_Dropship")));
		Ship->Start = From;
		Ship->Middle = Hover;
		Ship->End = To;
		Ship->Wait = HoverSeconds;
		Ship->Heading = Ship->GetActorRotation().Yaw;
		GameSounds::Play(Ship, TEXT("Dropship"));
	}
	return Ship;
}

void ADropship::DropRope(const FVector& Through)
{
	constexpr double Thick = 3.6;
	const FVector Top(Through.X, Through.Y, GetActorLocation().Z - 90.0);
	FHitResult Ground;
	const bool bGround = GetWorld()->LineTraceSingleByObjectType(Ground, Top, Top - FVector(0.0, 0.0, 3000.0), FCollisionObjectQueryParams(ECC_WorldStatic));
	const double Length = bGround ? Ground.Distance : 900.0;
	Rope->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	Rope->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/MI_Rubber.MI_Rubber")));
	// The engine's cylinder is 100 cm wide and high, with its middle at the origin.
	Rope->SetWorldLocationAndRotation(Top - FVector(0.0, 0.0, Length * 0.5), FQuat::Identity);
	Rope->SetWorldScale3D(FVector(Thick, Thick, Length) / 100.0);
	Rope->SetVisibility(true);
}

FVector ADropship::PlaceAt(float Seconds) const
{
	const float In = FMath::Clamp(Seconds / ArriveSeconds, 0.0f, 1.0f);
	const float Out = Wait > 0.0f ? FMath::Clamp((Seconds - ArriveSeconds - Wait) / LeaveSeconds, 0.0f, 1.0f) : 0.0f;
	const FVector Sway(12.0 * FMath::Sin(Seconds * 1.3), 9.0 * FMath::Cos(Seconds * 1.7), 14.0 * FMath::Sin(Seconds * 2.1));
	return FMath::Lerp(Start, Middle, FMath::InterpEaseOut(0.0f, 1.0f, In, 2.4f)) + (End - Middle) * FMath::Cube(Out) + Sway;
}

void ADropship::BlowDust()
{
	constexpr float Interval = 0.11f;
	constexpr double Reach = 1300.0; // no dust from higher up
	if (Age < NextDust)
	{
		return;
	}
	NextDust = Age + Interval;
	FHitResult Ground;
	const FVector Place = GetActorLocation();
	ABattleEffects* Effects = ABattleEffects::Get(this);
	if (Effects && GetWorld()->LineTraceSingleByObjectType(Ground, Place, Place - FVector(0.0, 0.0, Reach), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		Effects->ShowDustRing(Ground.ImpactPoint, 260.0, 4, 1100.0 * (1.0 - Ground.Distance / Reach) + 200.0);
	}
}

void ADropship::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	if (Wait > 0.0f && Age > ArriveSeconds + Wait + LeaveSeconds)
	{
		Destroy();
		return;
	}

	BlowDust();

	// It leans against its own braking and into its own acceleration, like a helicopter.
	constexpr float Step = 0.1f;
	const FVector Push = (PlaceAt(Age + Step) - 2.0 * PlaceAt(Age) + PlaceAt(FMath::Max(Age - Step, 0.0f))) / (Step * Step);
	const FVector Lean = FRotator(0.0, Heading, 0.0).UnrotateVector(Push);
	const FRotator Wanted(FMath::Clamp(-Lean.X * 0.012, -18.0, 18.0), Heading, FMath::Clamp(Lean.Y * 0.012, -18.0, 18.0));
	SetActorLocationAndRotation(PlaceAt(Age), FMath::RInterpTo(GetActorRotation(), Wanted, DeltaSeconds, 3.0f));
}
