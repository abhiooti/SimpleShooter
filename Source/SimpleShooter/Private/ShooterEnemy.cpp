#include "ShooterEnemy.h"
#include "CharacterArt.h"
#include "HealthComponent.h"
#include "ShooterAnimInstance.h"
#include "ShooterEnemyController.h"
#include "WeaponComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

AShooterEnemy::AShooterEnemy()
{
	PrimaryActorTick.bCanEverTick = false;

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

void AShooterEnemy::HandleDeath(AActor* Victim, AController* Killer)
{
	Weapon->StopFire();
	DetachFromControllerPendingDestroy();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	PlaceholderBody->SetRelativeRotation(FRotator(90.0, 0.0, 0.0)); // fall over
	SetLifeSpan(4.0f);
}
