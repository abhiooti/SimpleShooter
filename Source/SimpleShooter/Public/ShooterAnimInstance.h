#pragma once

#include "CoreMinimal.h"
#include "ClipAnimInstance.h"
#include "ShooterAnimInstance.generated.h"

class ACharacter;
class UWeaponComponent;

/** Chooses animations for a mannequin with a rifle. It reads the character's components, so the player and the enemies use the same class. */
UCLASS(Transient)
class SIMPLESHOOTER_API UShooterAnimInstance : public UClipAnimInstance
{
	GENERATED_BODY()

public:
	/** Flinches from a hit. The direction is the way the bullet flew. */
	void Flinch(const FVector& Along, bool bHard);

	/** Falls to the ground, away from the bullet. */
	void Die(const FVector& Along);

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void ChooseClips(float DeltaSeconds) override;
	virtual void OnFootDown(bool bLeft) override;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> Aim;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> Fire;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> Reload;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> JumpUp;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> Falling;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> SoftLanding;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> HardLanding;

	/** Forward, then clockwise in steps of 45 degrees. */
	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TArray<TObjectPtr<UAnimSequence>> Walk;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TArray<TObjectPtr<UAnimSequence>> Run;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TArray<TObjectPtr<UAnimSequence>> LightHits;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TArray<TObjectPtr<UAnimSequence>> HardHits;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TArray<TObjectPtr<UAnimSequence>> FallBack;

	UPROPERTY(VisibleAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> FallForward;

private:
	void TurnLegs(const ACharacter& Character, bool bStanding, float DeltaSeconds);
	void HoldRifle(const UWeaponComponent& Weapon, float DeltaSeconds);

	int32 LastShotCount = 0;
	double LastYaw = 0.0;
	double LegYaw = 0.0;
	float GripWeight = 1.0f;
	bool bTurning = false;
	double FallSpeed = 0.0;
	bool bWasFalling = false;
	bool bLandingHard = false;
	bool bReady = false;
	bool bDead = false;
};
