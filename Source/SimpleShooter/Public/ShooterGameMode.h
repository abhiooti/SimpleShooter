#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShooterGameMode.generated.h"

class ACinematicDirector;
class APawn;
class AShooterCharacter;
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

	/** When the last wave began, for its title. */
	double GetWaveStartTime() const { return WaveStartTime; }

	ACinematicDirector* GetDirector() const { return Director.Get(); }
	bool IsFilmPlaying() const;
	void SkipFilm() const;

	/** Play again if the match is over. During a film before that, skip it. */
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
	void BeginMatch();
	void PlayIntro(AShooterCharacter& Player);
	void EndIntro();
	void PlayWin(AShooterCharacter& Player, const AActor* LastEnemy);
	void PlayLoss(AShooterCharacter& Player);

	/** The way with the most room to walk, starting from where the character looks. */
	double FindOpenWay(const AShooterCharacter& Player) const;

	void StartNextWave();
	bool FindSpawnPoint(const APawn& Player, FVector& OutLocation) const;
	AShooterEnemy* SpawnEnemy(const FVector& Location, double Yaw);

	UFUNCTION()
	void HandleEnemyDied(AActor* Victim, AController* Killer);

	UFUNCTION()
	void HandlePlayerDied(AActor* Victim, AController* Killer);

	TWeakObjectPtr<ACinematicDirector> Director;
	TArray<TWeakObjectPtr<AShooterEnemy>> IntroEnemies;
	double WaveStartTime = -100.0;

	FTimerHandle WaveTimer;
	int32 Wave = 0;
	int32 Score = 0;
	int32 EnemiesLeft = 0;
	EShooterMatchState State = EShooterMatchState::Playing;
};
