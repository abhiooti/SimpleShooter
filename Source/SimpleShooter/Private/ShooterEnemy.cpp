#include "ShooterEnemy.h"
#include "CharacterArt.h"
#include "GameSounds.h"
#include "HealthComponent.h"
#include "ShooterAnimInstance.h"
#include "ShooterEnemyController.h"
#include "WeaponComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName EyeSlot(TEXT("GlowRed"));
	constexpr float EyeGlow = 8.0f; // as in Art/Source/materials.json
	constexpr float EyesOnAt = 1.1f; // when the head snaps up in the Boot clip
}

AShooterEnemy::AShooterEnemy()
{
	PrimaryActorTick.bCanEverTick = true; // only for the eyes while it powers up
	PrimaryActorTick.bStartWithTickEnabled = false;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	AIControllerClass = AShooterEnemyController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Turn towards whatever the controller is focused on, so it can sidestep while facing the player.
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0, 420.0, 0.0);
	GetCharacterMovement()->MaxWalkSpeed = PatrolSpeed;

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(RootComponent);
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetRelativeScale3D(FVector(0.8, 0.8, 1.9));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (BodyMesh.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(BodyMesh.Object);
	}

	CharacterArt::SetUp(*this, TEXT("SK_Robot"), UShooterAnimInstance::StaticClass(), { PlaceholderBody.Get() });

	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));

	// Same gun as the player, tuned to be beatable: weaker, slower and less accurate.
	Weapon = CreateDefaultSubobject<UWeaponComponent>(TEXT("Weapon"));
	Weapon->SetupAttachment(RootComponent);
	Weapon->SetRelativeLocation(FVector(50.0, 9.5, 45.0));
	Weapon->BaseDamage = 8.0f;
	Weapon->MinDamage = 4.0f;
	Weapon->SecondsBetweenShots = 0.2f;
	Weapon->Magazine.bInfiniteReserve = true;
	Weapon->Spread.Min = 2.0f;
	Weapon->Spread.Max = 6.0f;
}

void AShooterEnemy::BeginPlay()
{
	Super::BeginPlay();
	Health->OnDied.AddDynamic(this, &AShooterEnemy::HandleDeath);
}

void AShooterEnemy::SetRunning(bool bRunning)
{
	GetCharacterMovement()->MaxWalkSpeed = bRunning ? RunSpeed : PatrolSpeed;
}

void AShooterEnemy::SetEyes(float Glow)
{
	if (!Eyes)
	{
		const int32 Slot = GetMesh()->GetMaterialIndex(EyeSlot);
		Eyes = Slot != INDEX_NONE ? GetMesh()->CreateDynamicMaterialInstance(Slot) : nullptr;
	}
	if (Eyes)
	{
		Eyes->SetScalarParameterValue(TEXT("Glow"), Glow);
	}
}

void AShooterEnemy::PowerDown()
{
	CharacterArt::PlayScene(*this, TEXT("Off"), true);
	SetEyes(0.0f);
}

void AShooterEnemy::PowerUp()
{
	CharacterArt::PlayScene(*this, TEXT("Boot"));
	BootSeconds = 0.0f;
	SetActorTickEnabled(true);
}

void AShooterEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	BootSeconds += DeltaSeconds;
	const float On = BootSeconds - EyesOnAt;
	// Two dead flickers with the twitches, then on for good, too bright at first.
	const bool bFlicker = (BootSeconds > 0.35f && BootSeconds < 0.41f) || (BootSeconds > 0.75f && BootSeconds < 0.85f);
	SetEyes(On > 0.0f ? EyeGlow * (1.0f + 4.0f * FMath::Exp(-On * 5.0f)) : bFlicker ? EyeGlow * 0.4f : 0.0f);
	if (On > 1.5f)
	{
		SetActorTickEnabled(false);
	}
}

void AShooterEnemy::Wake()
{
	CharacterArt::StopScene(*this);
	SetEyes(EyeGlow);
	SetActorTickEnabled(false);
}

void AShooterEnemy::HandleDeath(AActor* Victim, AController* Killer)
{
	Weapon->StopFire();
	DetachFromControllerPendingDestroy();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	PlaceholderBody->SetRelativeRotation(FRotator(90.0, 0.0, 0.0)); // fall over
	SetEyes(0.0f);
	GameSounds::PlayAt(this, TEXT("RobotDown"), GetActorLocation());
	SetLifeSpan(6.0f); // long enough for the last one to lie there in the film
}
