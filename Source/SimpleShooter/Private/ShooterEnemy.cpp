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

namespace
{
	const FLinearColor Armour(0.26f, 0.03f, 0.022f); // dark red, so that nobody mistakes them for the player
	constexpr float LightsOnArmour = 6.0f;
	constexpr float LieSeconds = 14.0f;
}

AShooterEnemy::AShooterEnemy()
{
	PrimaryActorTick.bCanEverTick = true; // only to walk through a film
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
	GetCharacterMovement()->MaxAcceleration = 1200.0f;
	GetCharacterMovement()->BrakingDecelerationWalking = 1200.0f;

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(RootComponent);
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetRelativeScale3D(FVector(0.8, 0.8, 1.9));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (BodyMesh.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(BodyMesh.Object);
	}

	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));

	// Same gun as the player, tuned to be beatable: weaker, slower and less accurate.
	Weapon = CreateDefaultSubobject<UWeaponComponent>(TEXT("Weapon"));
	Weapon->SetupAttachment(RootComponent);
	Weapon->SetRelativeLocation(FVector(50.0, 17.0, 54.0));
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
	CharacterArt::Dress(*this, UShooterAnimInstance::StaticClass(), *Weapon, *PlaceholderBody);
	CharacterArt::Paint(*this, Armour, LightsOnArmour);
	Health->OnDied.AddDynamic(this, &AShooterEnemy::HandleDeath);
}

void AShooterEnemy::SetRunning(bool bRunning)
{
	GetCharacterMovement()->MaxWalkSpeed = bRunning ? RunSpeed : PatrolSpeed;
}

void AShooterEnemy::March(bool bOn)
{
	SetActorTickEnabled(bOn);
	Weapon->SetAlert(bOn);
	GetCharacterMovement()->MaxWalkSpeed = PatrolSpeed;
}

void AShooterEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AddMovementInput(GetActorForwardVector());
}

void AShooterEnemy::HandleDeath(AActor* Victim, AController* Killer)
{
	Weapon->StopFire(true);
	SetActorTickEnabled(false);
	CharacterArt::Fall(*this, Killer);
	DetachFromControllerPendingDestroy();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision); // the body itself falls to the ground
	PlaceholderBody->SetRelativeRotation(FRotator(90.0, 0.0, 0.0));
	SetLifeSpan(LieSeconds); // long enough for the last one to lie there in the film
}
