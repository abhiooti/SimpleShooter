#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ShooterEnemy.generated.h"

class UHealthComponent;
class UMaterialInstanceDynamic;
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

	/** Switched off for the intro: slumped over, with dark eyes. PowerUp takes about three seconds. */
	void PowerDown();
	void PowerUp();

	/** Straight to fighting, if the intro was skipped. */
	void Wake();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** Shown only until the art has been imported. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UWeaponComponent> Weapon;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float PatrolSpeed = 200.0f;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float RunSpeed = 450.0f;

private:
	void SetEyes(float Glow);

	UFUNCTION()
	void HandleDeath(AActor* Victim, AController* Killer);

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Eyes;

	float BootSeconds = 0.0f;
};
