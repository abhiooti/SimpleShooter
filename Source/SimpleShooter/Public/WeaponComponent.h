#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "TimerManager.h"
#include "ShooterRules.h"
#include "WeaponComponent.generated.h"

class APawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHitTargetSignature, bool, bKilled);

/**
 * An automatic hitscan gun. Attach it where the muzzle should be.
 * The player and the enemies use the same class with different numbers.
 */
UCLASS(ClassGroup = (Shooter), meta = (BlueprintSpawnableComponent))
class SIMPLESHOOTER_API UWeaponComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UWeaponComponent();

	void StartFire();
	void StopFire();
	void Reload();
	void SetAiming(bool bNewAiming) { bAiming = bNewAiming; }

	bool IsReloading() const;
	int32 GetLoadedAmmo() const { return Magazine.Loaded; }
	int32 GetShotsFired() const { return ShotsFired; }
	int32 GetReserveAmmo() const { return Magazine.Reserve; }

	float SecondsSinceLastShot() const;

	/** Half angle of the bullet cone in degrees. The crosshair is drawn from the same number. */
	float GetSpreadDegrees() const;

	UPROPERTY(BlueprintAssignable, Category = "Weapon")
	FOnHitTargetSignature OnHitTarget;

	UPROPERTY(EditAnywhere, Category = "Weapon")
	float BaseDamage = 25.0f;

	UPROPERTY(EditAnywhere, Category = "Weapon")
	float MinDamage = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Weapon")
	float FalloffStart = 1500.0f;

	UPROPERTY(EditAnywhere, Category = "Weapon")
	float FalloffEnd = 5000.0f;

	UPROPERTY(EditAnywhere, Category = "Weapon")
	float Range = 10000.0f;

	UPROPERTY(EditAnywhere, Category = "Weapon", meta = (ClampMin = "0.02"))
	float SecondsBetweenShots = 0.11f;

	UPROPERTY(EditAnywhere, Category = "Weapon", meta = (ClampMin = "0.01"))
	float ReloadSeconds = 1.6f;

	UPROPERTY(EditAnywhere, Category = "Weapon")
	float AimSpreadMultiplier = 0.4f;

	/** The rifle's muzzle is this far in front of where the bullet trace starts, so a gun pushed into a wall still hits the wall. */
	UPROPERTY(EditAnywhere, Category = "Weapon")
	float BarrelLength = 55.0f;

	ShooterRules::Magazine Magazine;
	ShooterRules::Spread Spread;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void FireShot();
	void FinishReload();

	/** The point under the crosshair, or the end of the range if nothing is there. */
	FVector FindAimPoint(const APawn& Shooter) const;
	void DamageTarget(const FHitResult& Hit, const FVector& ShotDirection, APawn& Shooter);

	FTimerHandle FireTimer;
	FTimerHandle ReloadTimer;
	double LastShotTime = -1000.0;
	int32 ShotsFired = 0;
	bool bAiming = false;
};
