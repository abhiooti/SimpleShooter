#include "ShooterGameMode.h"
#include "HealthComponent.h"
#include "ShooterCharacter.h"
#include "ShooterEnemy.h"
#include "ShooterHUD.h"
#include "ShooterRules.h"
#include "SimpleShooter.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

AShooterGameMode::AShooterGameMode()
{
	DefaultPawnClass = AShooterCharacter::StaticClass();
	HUDClass = AShooterHUD::StaticClass();
	EnemyClass = AShooterEnemy::StaticClass();
}

void AShooterGameMode::BeginPlay()
{
	Super::BeginPlay();
	GetWorldTimerManager().SetTimer(WaveTimer, this, &AShooterGameMode::StartNextWave, SecondsBetweenWaves, false);
}

void AShooterGameMode::StartNextWave()
{
	const AShooterCharacter* Player = Cast<AShooterCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player || State != EShooterMatchState::Playing)
	{
		return;
	}
	Player->GetHealth()->OnDied.AddUniqueDynamic(this, &AShooterGameMode::HandlePlayerDied);

	++Wave;
	const int32 Wanted = ShooterRules::EnemiesInWave(Wave);
	for (int32 Index = 0; Index < Wanted; ++Index)
	{
		FVector Location;
		if (FindSpawnPoint(*Player, Location) && SpawnEnemy(Location))
		{
			++EnemiesLeft;
		}
	}

	if (EnemiesLeft == 0)
	{
		// Without this the match would sit on an empty wave forever.
		UE_LOG(LogSimpleShooter, Error, TEXT("No enemies could spawn. Add a NavMeshBoundsVolume that covers the floor around the player."));
		--Wave;
		GetWorldTimerManager().SetTimer(WaveTimer, this, &AShooterGameMode::StartNextWave, SecondsBetweenWaves, false);
	}
}

bool AShooterGameMode::FindSpawnPoint(const APawn& Player, FVector& OutLocation) const
{
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Navigation)
	{
		return false;
	}

	// Only reachable points, so an enemy is never stuck where the player cannot find it.
	const FVector PlayerLocation = Player.GetActorLocation();
	for (int32 Attempt = 0; Attempt < 20; ++Attempt)
	{
		FNavLocation Point;
		if (Navigation->GetRandomReachablePointInRadius(PlayerLocation, MaxSpawnDistance, Point)
			&& FVector::Dist(Point.Location, PlayerLocation) >= MinSpawnDistance)
		{
			OutLocation = Point.Location + FVector(0.0, 0.0, 100.0); // lift the capsule off the floor
			return true;
		}
	}
	return false;
}

bool AShooterGameMode::SpawnEnemy(const FVector& Location)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

	const FRotator Rotation(0.0, FMath::FRandRange(0.0, 360.0), 0.0);
	AShooterEnemy* Enemy = GetWorld()->SpawnActor<AShooterEnemy>(EnemyClass, Location, Rotation, Params);
	if (!Enemy)
	{
		return false;
	}
	Enemy->GetHealth()->OnDied.AddDynamic(this, &AShooterGameMode::HandleEnemyDied);
	return true;
}

void AShooterGameMode::HandleEnemyDied(AActor* Victim, AController* Killer)
{
	--EnemiesLeft;
	Score += 100;

	if (EnemiesLeft > 0 || State != EShooterMatchState::Playing)
	{
		return;
	}
	if (Wave >= WavesToWin)
	{
		State = EShooterMatchState::Won;
		return;
	}
	GetWorldTimerManager().SetTimer(WaveTimer, this, &AShooterGameMode::StartNextWave, SecondsBetweenWaves, false);
}

void AShooterGameMode::HandlePlayerDied(AActor* Victim, AController* Killer)
{
	if (State == EShooterMatchState::Playing)
	{
		State = EShooterMatchState::Lost;
	}
}

void AShooterGameMode::RestartIfMatchOver()
{
	if (State != EShooterMatchState::Playing)
	{
		UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
	}
}
