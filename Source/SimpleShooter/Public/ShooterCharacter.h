#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ShooterCharacter.generated.h"

class UCameraComponent;
class UHealthComponent;
class UInputAction;
class UInputMappingContext;
class USpringArmComponent;
class UStaticMeshComponent;
class UWeaponComponent;
struct FInputActionValue;

/** The player: third-person camera, movement, sprinting, aiming and shooting. */
UCLASS()
class SIMPLESHOOTER_API AShooterCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AShooterCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	UHealthComponent* GetHealth() const { return Health; }
	UWeaponComponent* GetWeapon() const { return Weapon; }

	/** Lets go of the trigger and the sights when a film starts. */
	void DropControls();

	/** For a film: walks calmly straight ahead. */
	void Stroll(bool bOn) { bStrolling = bOn; UpdateMoveSpeed(); }

	/** Faces this way at once, together with the player's view. */
	void Face(double Yaw);

protected:
	virtual void BeginPlay() override;
	virtual void Landed(const FHitResult& Hit) override;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USpringArmComponent> CameraArm;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	/** Shown only if the art has not been imported. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UWeaponComponent> Weapon;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float WalkSpeed = 500.0f;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float SprintSpeed = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float AimWalkSpeed = 280.0f;

	UPROPERTY(EditAnywhere, Category = "Camera")
	float HipArmLength = 320.0f;

	UPROPERTY(EditAnywhere, Category = "Camera")
	float AimArmLength = 170.0f;

	UPROPERTY(EditAnywhere, Category = "Camera")
	float AimZoomSpeed = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Camera")
	float LookSensitivity = 0.7f;

private:
	void CreateInputActions();
	void UpdateMoveSpeed();
	void UpdateRecoil(float DeltaSeconds);

	/** With the back to a wall the camera would end up inside the body. */
	void HideFromCloseCamera();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartAim();
	void StopAim();
	void StartSprint();
	void StopSprint();
	void StartFire();
	void StopFire();
	void ReloadWeapon();
	void RestartMatch();
	void StartJump();

	/** For any key that would act. Skips the film if one is playing, and then the key does nothing else. */
	bool SkippedFilm() const;

	UFUNCTION()
	void HandleDeath(AActor* Victim, AController* Killer);

	UPROPERTY()
	TObjectPtr<UInputMappingContext> InputMapping;

	UPROPERTY()
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY()
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY()
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY()
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY()
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY()
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY()
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY()
	TObjectPtr<UInputAction> RestartAction;

	FRotator Kick = FRotator::ZeroRotator; // how far the last shots have thrown the view, in degrees
	FRotator KickSpeed = FRotator::ZeroRotator;
	int32 LastShotCount = 0;
	bool bAiming = false;
	bool bSprinting = false;
	bool bStrolling = false;
};
