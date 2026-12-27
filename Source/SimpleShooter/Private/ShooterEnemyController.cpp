#include "ShooterEnemyController.h"
#include "HealthComponent.h"
#include "ShooterCharacter.h"
#include "ShooterEnemy.h"
#include "ShooterGameMode.h"
#include "WeaponComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "TimerManager.h"

using ShooterRules::EnemyMode;

AShooterEnemyController::AShooterEnemyController()
{
	Senses = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Senses"));
	SetPerceptionComponent(*Senses);

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 2500.0f;
	SightConfig->LoseSightRadius = 3000.0f;
	SightConfig->PeripheralVisionAngleDegrees = 70.0f; // to each side
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
	Senses->ConfigureSense(*SightConfig);
	Senses->SetDominantSense(SightConfig->GetSenseImplementation());
}

void AShooterEnemyController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	Enemy = Cast<AShooterEnemy>(InPawn);
	if (!Enemy.IsValid())
	{
		return;
	}
	HomeLocation = InPawn->GetActorLocation();

	Senses->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &AShooterEnemyController::HandlePerception);
	Enemy->GetHealth()->OnDamaged.AddUniqueDynamic(this, &AShooterEnemyController::HandleDamaged);

	// A random first delay spreads a wave's thinking over several frames.
	GetWorldTimerManager().SetTimer(ThinkTimer, this, &AShooterEnemyController::Think, ThinkInterval, true, FMath::FRandRange(0.01f, ThinkInterval));
}

void AShooterEnemyController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(ThinkTimer);
	Super::OnUnPossess();
}

FVector AShooterEnemyController::GetFocalPointOnActor(const AActor* Actor) const
{
	const AShooterCharacter* Player = Cast<AShooterCharacter>(Actor);
	FVector Part;
	return Player && Enemy.IsValid() && Player->FindOpenPart(Enemy->GetPawnViewLocation(), Enemy.Get(), Part) ? Part : Super::GetFocalPointOnActor(Actor);
}

void AShooterEnemyController::HandlePerception(AActor* Actor, FAIStimulus Stimulus)
{
	APawn* SeenPawn = Cast<APawn>(Actor);
	if (!SeenPawn || !SeenPawn->IsPlayerControlled())
	{
		return; // other enemies are not interesting
	}

	Target = SeenPawn;
	bCanSeeTarget = Stimulus.WasSuccessfullySensed();
	LastKnownLocation = Stimulus.StimulusLocation;
	LastSeenTime = GetWorld()->GetTimeSeconds();
}

void AShooterEnemyController::HandleDamaged(float Amount, AController* Attacker)
{
	// Being shot from behind gives the shooter away.
	APawn* AttackerPawn = Attacker ? Attacker->GetPawn() : nullptr;
	if (AttackerPawn && !bCanSeeTarget)
	{
		Target = AttackerPawn;
		LastKnownLocation = AttackerPawn->GetActorLocation();
		LastSeenTime = GetWorld()->GetTimeSeconds();
	}
}

bool AShooterEnemyController::IsTargetAlive() const
{
	const UHealthComponent* TargetHealth = Target.IsValid() ? Target->FindComponentByClass<UHealthComponent>() : nullptr;
	return TargetHealth && TargetHealth->IsAlive();
}

void AShooterEnemyController::Think()
{
	if (!Enemy.IsValid())
	{
		return;
	}

	const AShooterGameMode* GameMode = GetWorld()->GetAuthGameMode<AShooterGameMode>();
	if (GameMode && GameMode->IsCalm())
	{
		StopMovement();
		Enemy->GetWeapon()->StopFire(true);
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	ShooterRules::EnemySenses Input;
	if (IsTargetAlive())
	{
		if (bCanSeeTarget)
		{
			LastKnownLocation = Target->GetActorLocation();
			LastSeenTime = Now;
		}
		Input.bCanSeeTarget = bCanSeeTarget;
		Input.DistanceToTarget = static_cast<float>(FVector::Dist(Enemy->GetActorLocation(), LastKnownLocation));
		Input.SecondsSinceSeen = static_cast<float>(Now - LastSeenTime);
	}

	const EnemyMode NewMode = ShooterRules::ChooseMode(Mode, Input, Tuning);
	if (NewMode != Mode)
	{
		EnterMode(NewMode);
	}

	switch (Mode)
	{
	case EnemyMode::Patrol:
		WanderNear(HomeLocation, PatrolRadius);
		break;
	case EnemyMode::Chase:
		MoveToLocation(LastKnownLocation, 50.0f);
		break;
	case EnemyMode::Attack:
		UpdateAttack();
		break;
	case EnemyMode::Search:
		WanderNear(LastKnownLocation, SearchRadius);
		break;
	}
}

void AShooterEnemyController::EnterMode(EnemyMode NewMode)
{
	Mode = NewMode;
	StopMovement();
	Enemy->SetRunning(Mode != EnemyMode::Patrol);
	Enemy->GetWeapon()->SetAlert(Mode == EnemyMode::Attack || Mode == EnemyMode::Search);

	if (Mode == EnemyMode::Attack)
	{
		SetFocus(Target.Get());
		AttackStartTime = GetWorld()->GetTimeSeconds();
	}
	else
	{
		ClearFocus(EAIFocusPriority::Gameplay);
		Enemy->GetWeapon()->StopFire();
	}
}

void AShooterEnemyController::UpdateAttack()
{
	WanderNear(Enemy->GetActorLocation(), StrafeRadius);

	// Starting with the pause gives the player a moment to react to being spotted.
	const double Cycle = FMath::Fmod(GetWorld()->GetTimeSeconds() - AttackStartTime, static_cast<double>(PauseSeconds + BurstSeconds));
	if (Cycle >= PauseSeconds)
	{
		Enemy->GetWeapon()->StartFire();
	}
	else
	{
		Enemy->GetWeapon()->StopFire();
	}
}

void AShooterEnemyController::WanderNear(const FVector& Center, float Radius)
{
	if (GetMoveStatus() != EPathFollowingStatus::Idle)
	{
		return; // still walking to the last point
	}

	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Point;
	if (Navigation && Navigation->GetRandomReachablePointInRadius(Center, Radius, Point))
	{
		MoveToLocation(Point.Location, 50.0f);
	}
}
