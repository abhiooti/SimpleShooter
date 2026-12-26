#include "ShooterGameMode.h"
#include "BattleEffects.h"
#include "CharacterArt.h"
#include "CinematicDirector.h"
#include "Dropship.h"
#include "GameSounds.h"
#include "HealthComponent.h"
#include "ShooterCharacter.h"
#include "ShooterEnemy.h"
#include "ShooterHUD.h"
#include "ShooterRules.h"
#include "SimpleShooter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* AgainOption = TEXT("Again");
	const FVector HoverHeight(0.0, 0.0, 960.0); // of the ship over the soldier's feet
	const FVector HatchHeight(0.0, 0.0, 690.0); // where the jump starts

	FVector FeetOf(const ACharacter& Character)
	{
		return Character.GetActorLocation() - FVector(0.0, 0.0, Character.GetDefaultHalfHeight());
	}
}

AShooterGameMode::AShooterGameMode()
{
	DefaultPawnClass = AShooterCharacter::StaticClass();
	HUDClass = AShooterHUD::StaticClass();
	EnemyClass = AShooterEnemy::StaticClass();
}

void AShooterGameMode::BeginPlay()
{
	Super::BeginPlay();
	Director = GetWorld()->SpawnActor<ACinematicDirector>();
	GetWorld()->SpawnActor<ABattleEffects>();
	GameSounds::Loop(this, TEXT("Ambience"));
	GameSounds::Loop(this, TEXT("Music"));

	// A tick later, when the player's pawn is sure to exist.
	GetWorldTimerManager().SetTimerForNextTick(this, &AShooterGameMode::BeginMatch);
}

void AShooterGameMode::BeginMatch()
{
	AShooterCharacter* Player = Cast<AShooterCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player)
	{
		return;
	}
	Player->GetHealth()->OnDied.AddUniqueDynamic(this, &AShooterGameMode::HandlePlayerDied);
	if (UGameplayStatics::HasOption(OptionsString, AgainOption))
	{
		// Nobody wants to watch the intro again after every defeat.
		GetWorldTimerManager().SetTimer(WaveTimer, this, &AShooterGameMode::StartNextWave, 1.5f, false);
	}
	else
	{
		PlayIntro(*Player);
	}
}

bool AShooterGameMode::IsFilmPlaying() const
{
	return Director.IsValid() && Director->IsPlaying();
}

void AShooterGameMode::SkipFilm() const
{
	if (Director.IsValid())
	{
		Director->Skip();
	}
}

void AShooterGameMode::PlayIntro(AShooterCharacter& Player)
{
	AShooterCharacter* Soldier = &Player;
	Player.SetActorHiddenInGame(true); // still in the ship

	const FVector Forward = Player.GetActorForwardVector();
	const FVector Right = Player.GetActorRightVector();
	const FVector Feet = FeetOf(Player);

	// The first wave is already in the yard.
	Wave = 1;
	const int32 Count = ShooterRules::EnemiesInWave(Wave);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const double Side = Index - (Count - 1) * 0.5;
		const FVector Place = Player.GetActorLocation() + Forward * (1750.0 + 110.0 * FMath::Abs(Side)) + Right * Side * 210.0;
		if (AShooterEnemy* Enemy = SpawnEnemy(Place, Player.GetActorRotation().Yaw + 180.0))
		{
			IntroEnemies.Add(Enemy);
			++EnemiesLeft;
		}
	}
	if (IntroEnemies.IsEmpty())
	{
		// Something is in the way, so start like any other wave.
		Wave = 0;
		EndIntro();
		return;
	}
	const TWeakObjectPtr<AShooterEnemy> Leader = IntroEnemies[IntroEnemies.Num() / 2];

	ADropship::Spawn(*GetWorld(), Feet - Forward * 4200.0 - Right * 1500.0 + FVector(0.0, 0.0, 1900.0), Feet + HoverHeight, Feet + Forward * 5200.0 + Right * 1800.0 + FVector(0.0, 0.0, 2600.0), 2.0f);

	// Distances are in cm from the character's feet: forward, right, up.
	TArray<FCameraShot> Shots;

	FCameraShot& Arrival = Shots.AddDefaulted_GetRef();
	Arrival.Around = Soldier;
	Arrival.From = FVector(1500.0, 620.0, 260.0);
	Arrival.To = FVector(1100.0, 420.0, 150.0);
	Arrival.LookFrom = FVector(-600.0, -200.0, 1050.0);
	Arrival.LookTo = FVector(0.0, 0.0, 780.0);
	Arrival.LensFrom = 22.0f;
	Arrival.LensTo = 26.0f;
	Arrival.Seconds = 4.0f;
	Arrival.bFadeIn = true;
	Arrival.Title = TEXT("THE OUTPOST");
	Arrival.Subtitle = TEXT("No signal for nine hours");

	FCameraShot& Landing = Shots.AddDefaulted_GetRef(); // a real fall, so the body and the dust move as they would in the game
	Landing.Around = Soldier;
	Landing.From = FVector(430.0, -190.0, 24.0);
	Landing.To = FVector(370.0, -150.0, 34.0);
	Landing.LookFrom = FVector(0.0, 0.0, 330.0);
	Landing.LookTo = FVector(0.0, 0.0, 88.0);
	Landing.LensFrom = 22.0f;
	Landing.LensTo = 27.0f;
	Landing.Seconds = 2.1f;
	Landing.bStay = true;
	Landing.Cues.Add({ 0.0f, [Soldier]
	{
		Soldier->SetActorLocation(Soldier->GetActorLocation() + HatchHeight);
		Soldier->SetActorHiddenInGame(false);
		Soldier->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	} });

	FCameraShot& Ready = Shots.AddDefaulted_GetRef(); // a fresh magazine, close up
	Ready.Around = Soldier;
	Ready.From = FVector(150.0, -95.0, 128.0);
	Ready.To = FVector(128.0, -58.0, 150.0);
	Ready.LookFrom = FVector(20.0, 0.0, 130.0);
	Ready.LookTo = FVector(8.0, 0.0, 154.0);
	Ready.LensFrom = 38.0f;
	Ready.LensTo = 46.0f;
	Ready.Seconds = 2.3f;
	Ready.Cues.Add({ 0.0f, [this, Soldier]
	{
		CharacterArt::PlayScene(*Soldier, TEXT("Rifle/MM_Rifle_Reload"));
		GameSounds::PlayAt(this, TEXT("Reload"), Soldier->GetPawnViewLocation());
	} });

	FCameraShot& Patrol = Shots.AddDefaulted_GetRef(); // the enemy squad comes closer, and the camera backs away from it
	Patrol.Around = Leader.Get();
	Patrol.From = FVector(330.0, -170.0, 38.0);
	Patrol.To = FVector(270.0, -70.0, 84.0);
	Patrol.LookFrom = FVector(0.0, 30.0, 105.0);
	Patrol.LookTo = FVector(0.0, 0.0, 142.0);
	Patrol.LensFrom = 26.0f;
	Patrol.LensTo = 32.0f;
	Patrol.Seconds = 3.4f;
	Patrol.Title = TEXT("WAVE 1");
	Patrol.Subtitle = TEXT("They were waiting");
	Patrol.Cues.Add({ 0.0f, [this, Soldier]
	{
		CharacterArt::StopScene(*Soldier);
		for (const TWeakObjectPtr<AShooterEnemy>& Enemy : IntroEnemies)
		{
			if (Enemy.IsValid())
			{
				Enemy->March(true);
			}
		}
	} });

	FCameraShot& Stand = Shots.AddDefaulted_GetRef(); // ends close to where the game's camera is
	Stand.Around = Soldier;
	Stand.From = FVector(-190.0, -130.0, 120.0);
	Stand.To = FVector(-270.0, 40.0, 165.0);
	Stand.LookFrom = Stand.LookTo = FVector(700.0, 0.0, 120.0);
	Stand.LensFrom = 32.0f;
	Stand.LensTo = 24.0f;
	Stand.Seconds = 1.4f;

	Director->Play(MoveTemp(Shots), [this] { EndIntro(); });
}

void AShooterGameMode::EndIntro()
{
	if (AShooterCharacter* Player = Cast<AShooterCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Player->SetActorHiddenInGame(false); // the film may have been skipped before the jump
		CharacterArt::StopScene(*Player);
	}
	for (const TWeakObjectPtr<AShooterEnemy>& Enemy : IntroEnemies)
	{
		if (Enemy.IsValid())
		{
			Enemy->March(false);
		}
	}
	if (IntroEnemies.IsEmpty())
	{
		StartNextWave();
	}
	else
	{
		WaveStartTime = GetWorld()->GetTimeSeconds();
		GameSounds::Play(this, TEXT("Wave"));
	}
}

void AShooterGameMode::PlayWin(AShooterCharacter& Player, const AActor* LastEnemy)
{
	Player.DropControls();
	GameSounds::Play(this, TEXT("Win"));
	AShooterCharacter* Soldier = &Player;
	TArray<FCameraShot> Shots;

	FCameraShot& LastKill = Shots.AddDefaulted_GetRef();
	LastKill.Around = Cast<ACharacter>(LastEnemy);
	LastKill.From = FVector(270.0, -310.0, 60.0);
	LastKill.To = FVector(290.0, -120.0, 60.0);
	LastKill.LookFrom = FVector(0.0, 0.0, 125.0);
	LastKill.LookTo = FVector(-40.0, 0.0, 35.0);
	LastKill.LensFrom = 28.0f;
	LastKill.LensTo = 32.0f;
	LastKill.Seconds = 2.6f;
	LastKill.bAnySide = true;
	LastKill.Speed = 0.4f;

	FCameraShot& AllClear = Shots.AddDefaulted_GetRef(); // walks towards the camera while the ship comes in behind
	AllClear.Around = Soldier;
	AllClear.From = FVector(330.0, -150.0, 62.0);
	AllClear.To = FVector(235.0, 70.0, 118.0);
	AllClear.LookFrom = FVector(0.0, 0.0, 120.0);
	AllClear.LookTo = FVector(0.0, 0.0, 146.0);
	AllClear.LensFrom = 30.0f;
	AllClear.LensTo = 38.0f;
	AllClear.Seconds = 4.2f;
	AllClear.Cues.Add({ 0.0f, [this, Soldier]
	{
		Soldier->Face(FindOpenWay(*Soldier));
		Soldier->Stroll(true);
	} });
	AllClear.Cues.Add({ 1.2f, [this, Soldier]
	{
		const FVector Feet = FeetOf(*Soldier) + Soldier->GetActorForwardVector() * 480.0; // where the walk will end
		const FVector Forward = Soldier->GetActorForwardVector();
		const FVector Right = Soldier->GetActorRightVector();
		ADropship::Spawn(*GetWorld(), Feet - Forward * 3200.0 + Right * 2600.0 + FVector(0.0, 0.0, 2300.0), Feet - Forward * 420.0 + FVector(0.0, 0.0, 720.0), Feet, 0.0f);
	} });

	FCameraShot& RideHome = Shots.AddDefaulted_GetRef();
	RideHome.Around = Soldier;
	RideHome.From = FVector(430.0, -230.0, 28.0);
	RideHome.To = FVector(520.0, -170.0, 34.0);
	RideHome.LookFrom = FVector(-60.0, -150.0, 215.0); // the soldier stands beside the words
	RideHome.LookTo = FVector(-60.0, -190.0, 275.0);
	RideHome.LensFrom = 22.0f;
	RideHome.LensTo = 20.0f;
	RideHome.Seconds = 8.0f;
	RideHome.bAnySide = true;
	RideHome.bHold = true;
	RideHome.Cues.Add({ 0.0f, [Soldier]
	{
		Soldier->Stroll(false);
		CharacterArt::PlayScene(*Soldier, TEXT("Unarmed/MM_Idle"), true, 0.5f); // the rifle hangs from one hand
	} });

	Director->Play(MoveTemp(Shots));
}

void AShooterGameMode::PlayLoss(AShooterCharacter& Player)
{
	GameSounds::Play(this, TEXT("Lose"));
	TArray<FCameraShot> Shots;

	FCameraShot& Falling = Shots.AddDefaulted_GetRef();
	Falling.Around = &Player;
	Falling.From = FVector(120.0, -290.0, 50.0);
	Falling.To = FVector(-60.0, -300.0, 38.0);
	Falling.LookFrom = FVector(0.0, 0.0, 105.0);
	Falling.LookTo = FVector(-45.0, 0.0, 30.0);
	Falling.LensFrom = 28.0f;
	Falling.LensTo = 34.0f;
	Falling.Seconds = 2.8f;
	Falling.bAnySide = true;
	Falling.Speed = 0.45f;

	FCameraShot& Alone = Shots.AddDefaulted_GetRef(); // rises away from the body
	Alone.Around = &Player;
	Alone.From = FVector(130.0, 60.0, 220.0);
	Alone.To = FVector(60.0, 120.0, 900.0);
	Alone.LookFrom = FVector(-60.0, 0.0, 10.0);
	Alone.LookTo = FVector(-40.0, 0.0, 10.0);
	Alone.LensFrom = 28.0f;
	Alone.LensTo = 24.0f;
	Alone.Seconds = 12.0f;
	Alone.bAnySide = true;
	Alone.bHold = true;

	Director->Play(MoveTemp(Shots));
}

double AShooterGameMode::FindOpenWay(const AShooterCharacter& Player) const
{
	constexpr double Wanted = 900.0;
	const FVector Start = Player.GetActorLocation();
	double Best = 0.0;
	double BestYaw = Player.GetActorRotation().Yaw;
	for (const double Turn : { 0.0, 45.0, -45.0, 90.0, -90.0, 135.0, -135.0, 180.0 })
	{
		const double Yaw = Player.GetActorRotation().Yaw + Turn;
		FHitResult Hit;
		const bool bBlocked = GetWorld()->SweepSingleByObjectType(Hit, Start, Start + FRotator(0.0, Yaw, 0.0).Vector() * Wanted, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(60.0f));
		const double Room = bBlocked ? Hit.Distance : Wanted;
		if (Room > Best)
		{
			Best = Room;
			BestYaw = Yaw;
		}
	}
	return BestYaw;
}

void AShooterGameMode::StartNextWave()
{
	const AShooterCharacter* Player = Cast<AShooterCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player || State != EShooterMatchState::Playing)
	{
		return;
	}

	++Wave;
	WaveStartTime = GetWorld()->GetTimeSeconds();
	GameSounds::Play(this, TEXT("Wave"));
	const int32 Wanted = ShooterRules::EnemiesInWave(Wave);
	for (int32 Index = 0; Index < Wanted; ++Index)
	{
		FVector Location;
		if (FindSpawnPoint(*Player, Location) && SpawnEnemy(Location, FMath::FRandRange(0.0, 360.0)))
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

AShooterEnemy* AShooterGameMode::SpawnEnemy(const FVector& Location, double Yaw)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

	AShooterEnemy* Enemy = GetWorld()->SpawnActor<AShooterEnemy>(EnemyClass, Location, FRotator(0.0, Yaw, 0.0), Params);
	if (Enemy)
	{
		Enemy->GetHealth()->OnDied.AddDynamic(this, &AShooterGameMode::HandleEnemyDied);
	}
	return Enemy;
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
		if (AShooterCharacter* Player = Cast<AShooterCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			PlayWin(*Player, Victim);
		}
		return;
	}
	GetWorldTimerManager().SetTimer(WaveTimer, this, &AShooterGameMode::StartNextWave, SecondsBetweenWaves, false);
}

void AShooterGameMode::HandlePlayerDied(AActor* Victim, AController* Killer)
{
	if (State == EShooterMatchState::Playing)
	{
		State = EShooterMatchState::Lost;
		PlayLoss(*CastChecked<AShooterCharacter>(Victim));
	}
}

void AShooterGameMode::RestartIfMatchOver()
{
	if (State != EShooterMatchState::Playing)
	{
		UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)), true, AgainOption);
	}
	else
	{
		SkipFilm();
	}
}
