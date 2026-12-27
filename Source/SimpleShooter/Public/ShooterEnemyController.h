#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "ShooterRules.h"
#include "ShooterEnemyController.generated.h"

class AShooterEnemy;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;

/**
 * The enemy's brain. Sight tells it where the player is, ShooterRules::ChooseMode picks what to do,
 * and this class carries it out. It thinks five times a second instead of every frame.
 */
UCLASS()
class SIMPLESHOOTER_API AShooterEnemyController : public AAIController
{
	GENERATED_BODY()

public:
	AShooterEnemyController();

	/** Aims at whatever part of the player is not behind cover. */
	virtual FVector GetFocalPointOnActor(const AActor* Actor) const override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	UPROPERTY(VisibleAnywhere, Category = "AI")
	TObjectPtr<UAIPerceptionComponent> Senses;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	UPROPERTY(EditAnywhere, Category = "AI")
	float ThinkInterval = 0.2f;

	UPROPERTY(EditAnywhere, Category = "AI")
	float PatrolRadius = 1500.0f;

	UPROPERTY(EditAnywhere, Category = "AI")
	float SearchRadius = 600.0f;

	UPROPERTY(EditAnywhere, Category = "AI")
	float StrafeRadius = 350.0f;

	/** Fire for a moment, then pause, so the player gets a gap to answer. */
	UPROPERTY(EditAnywhere, Category = "AI")
	float BurstSeconds = 0.8f;

	UPROPERTY(EditAnywhere, Category = "AI")
	float PauseSeconds = 1.1f;

private:
	UFUNCTION()
	void HandlePerception(AActor* Actor, FAIStimulus Stimulus);

	UFUNCTION()
	void HandleDamaged(float Amount, AController* Attacker);

	void Think();
	void EnterMode(ShooterRules::EnemyMode NewMode);
	void UpdateAttack();
	void WanderNear(const FVector& Center, float Radius);
	bool IsTargetAlive() const;

	TWeakObjectPtr<AShooterEnemy> Enemy;
	TWeakObjectPtr<APawn> Target;

	ShooterRules::EnemyMode Mode = ShooterRules::EnemyMode::Patrol;
	ShooterRules::EnemyTuning Tuning;

	FTimerHandle ThinkTimer;
	FVector HomeLocation = FVector::ZeroVector;
	FVector LastKnownLocation = FVector::ZeroVector;
	double LastSeenTime = -1.0e9;
	double AttackStartTime = 0.0;
	bool bCanSeeTarget = false;
};
