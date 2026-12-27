#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ShooterEnemy.generated.h"

class UHealthComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UWeaponComponent;

/** The enemy's body. The thinking is in AShooterEnemyController. */
UCLASS()
class SIMPLESHOOTER_API AShooterEnemy : public ACharacter
{
	GENERATED_BODY()

public:
	AShooterEnemy();

	UHealthComponent* GetHealth() const { return Health; }
	UWeaponComponent* GetWeapon() const { return Weapon; }

	void SetRunning(bool bRunning);

	/** For the intro: walks straight ahead with the rifle up. */
	void March(bool bOn);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** Shown only if the art has not been imported. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UWeaponComponent> Weapon;

	/** A little red light on the chest, so that they can be seen in the shade. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> Lamp;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float PatrolSpeed = 200.0f;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float RunSpeed = 450.0f;

private:
	UFUNCTION()
	void HandleDeath(AActor* Victim, AController* Killer);
};
