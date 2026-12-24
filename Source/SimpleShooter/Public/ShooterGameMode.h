#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShooterGameMode.generated.h"

class APawn;
class AShooterEnemy;

UENUM(BlueprintType)
enum class EShooterMatchState : uint8
{
	Playing,
	Won,
	Lost
};

/** Runs the match: spawns waves, keeps score, and decides when it is won or lost. */
UCLASS()
class SIMPLESHOOTER_API AShooterGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AShooterGameMode();

	int32 GetWave() const { return Wave; }
	int32 GetScore() const { return Score; }
	int32 GetEnemiesLeft() const { return EnemiesLeft; }
	EShooterMatchState GetMatchState() const { return State; }

	void RestartIfMatchOver();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "Waves")
	TSubclassOf<AShooterEnemy> EnemyClass;

	UPROPERTY(EditAnywhere, Category = "Waves")
	int32 WavesToWin = 5;

	UPROPERTY(EditAnywhere, Category = "Waves")
	float SecondsBetweenWaves = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Waves")
	float MinSpawnDistance = 1200.0f;

	UPROPERTY(EditAnywhere, Category = "Waves")
	float MaxSpawnDistance = 3000.0f;

private:
	void StartNextWave();
	bool FindSpawnPoint(const APawn& Player, FVector& OutLocation) const;
	bool SpawnEnemy(const FVector& Location);

	UFUNCTION()
	void HandleEnemyDied(AActor* Victim, AController* Killer);

	UFUNCTION()
	void HandlePlayerDied(AActor* Victim, AController* Killer);

	FTimerHandle WaveTimer;
	int32 Wave = 0;
	int32 Score = 0;
	int32 EnemiesLeft = 0;
	EShooterMatchState State = EShooterMatchState::Playing;
};
