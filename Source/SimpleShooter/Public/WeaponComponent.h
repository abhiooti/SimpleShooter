#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "TimerManager.h"
#include "ShooterRules.h"
#include "WeaponComponent.generated.h"

class APawn;
class USkeletalMeshComponent;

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

	/** A quick tap still gets its shot, unless it has to stop at once. */
	void StopFire(bool bAtOnce = false);
	void Reload();
	void Resupply() { Magazine.Resupply(); }
	void SetAiming(bool bNewAiming) { bAiming = bNewAiming; }

	/** Crouching holds the gun steadier. It also takes longer to come up from behind cover, and it goes back down sooner. */
	void SetCrouched(bool bNewCrouched) { bCrouched = bNewCrouched; }

	/** While the shooter is still leaning out, the rifle points at the cover. Shots wait until this is over. */
	void HoldBack(bool bHold) { bHeldBack = bHold; }

	/** Keeps the rifle up between two bursts. */
	void SetAlert(bool bNewAlert) { bAlert = bNewAlert; }

	/** Takes the rifle down from the shoulder at once, instead of a moment after the last shot. */
	void Lower() { LastShotTime = -1000.0; }

	/** Puts the rifle's model into the right hand. Until then the gun is invisible. */
	void AttachModel(USkeletalMeshComponent& Body);

	/** The rifle is up, or should be. When it is not, a running character carries it low. */
	bool IsRaised() const;

	bool IsReloading() const;

	/** How much of the reload is done, from 0 to 1. */
	float GetReloadShare() const;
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
	float ReloadSeconds = 2.2f; // as long as the animation, so the hands move at a natural speed

	UPROPERTY(EditAnywhere, Category = "Weapon")
	float AimSpreadMultiplier = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Weapon")
	float CrouchSpreadMultiplier = 0.65f;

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
	void ShowShot(const FVector& End, const FHitResult* Hit) const;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Model;

	FTimerHandle FireTimer;
	FTimerHandle ReloadTimer;
	double LastShotTime = -1000.0;
	int32 ShotsFired = 0;
	bool bAiming = false;
	bool bCrouched = false;
	bool bHeldBack = false;
	bool bAlert = false;
	bool bTriggerHeld = false;
	bool bShotDue = false; // the trigger was pulled, but the first shot has not left yet
};
