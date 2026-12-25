#include "ShotEffect.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr double TracerSpeed = 18000.0; // cm/s, fast but still visible
	constexpr double TracerLength = 160.0;
	constexpr float FlashSeconds = 0.05f;
	constexpr float SparkSeconds = 0.09f;
}

AShotEffect::AShotEffect()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> Glow(TEXT("/Game/Materials/MI_GlowWarm.MI_GlowWarm"));
	const auto MakeGlow = [&](const TCHAR* Name)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetStaticMesh(Sphere.Get());
		Mesh->SetMaterial(0, Glow.Get());
		return Mesh;
	};
	Tracer = MakeGlow(TEXT("Tracer"));
	Spark = MakeGlow(TEXT("Spark"));

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(RootComponent);
	Flash->SetLightColor(FLinearColor(1.0f, 0.6f, 0.25f));
	Flash->SetIntensity(6000.0f);
	Flash->SetAttenuationRadius(350.0f);
	Flash->SetCastShadows(false);
}

void AShotEffect::Spawn(UWorld& World, const FVector& Muzzle, const FVector& End, bool bHitSomething)
{
	const FVector Path = End - Muzzle;
	AShotEffect* Effect = World.SpawnActor<AShotEffect>(Muzzle, Path.Rotation());
	if (!Effect)
	{
		return;
	}
	Effect->Start = Muzzle;
	Effect->Direction = Path.GetSafeNormal();
	Effect->Distance = Path.Size();
	Effect->bSparkAtEnd = bHitSomething;
	Effect->Tracer->SetRelativeScale3D(FVector(TracerLength / 100.0, 0.025, 0.025)); // the sphere is 100 cm wide
	Effect->Spark->SetRelativeScale3D(FVector(0.16)); // starts out as the muzzle flash
}

void AShotEffect::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	Flash->SetVisibility(Age < FlashSeconds);

	Travelled += TracerSpeed * DeltaSeconds;
	if (Travelled < Distance)
	{
		Tracer->SetWorldLocation(Start + Direction * Travelled);
		Spark->SetVisibility(Age < FlashSeconds);
		return;
	}

	Tracer->SetVisibility(false);
	SparkAge += DeltaSeconds;
	if (!bSparkAtEnd || SparkAge > SparkSeconds)
	{
		Destroy();
		return;
	}
	Spark->SetVisibility(true);
	Spark->SetWorldLocation(Start + Direction * Distance);
	Spark->SetRelativeScale3D(FVector(0.14 * (1.0 - SparkAge / SparkSeconds)));
}
