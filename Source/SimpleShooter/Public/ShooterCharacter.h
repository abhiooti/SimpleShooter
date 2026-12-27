#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Perception/AISightTargetInterface.h"
#include "ShooterRules.h"
#include "ShooterCharacter.generated.h"

class UCameraComponent;
class UCapsuleComponent;
class UHealthComponent;
class UInputAction;
class UInputMappingContext;
class USpringArmComponent;
class UStaticMeshComponent;
class UWeaponComponent;
struct FInputActionValue;

/** The player: third-person camera, movement, sprinting, crouching, peeking around cover, aiming and shooting. */
UCLASS()
class SIMPLESHOOTER_API AShooterCharacter : public ACharacter, public IAISightTargetInterface
{
	GENERATED_BODY()

public:
	AShooterCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	UHealthComponent* GetHealth() const { return Health; }
	UWeaponComponent* GetWeapon() const { return Weapon; }
	const ShooterRules::Stance& GetStance() const { return Stance; }

	/** Finds a part of the body that can be seen from there. Returns false if cover hides all of it. */
	bool FindOpenPart(const FVector& From, const AActor* Viewer, FVector& OutPart) const;

	virtual UAISense_Sight::EVisibilityResult CanBeSeenFrom(const FCanBeSeenFromContext& Context, FVector& OutSeenLocation, int32& OutNumberOfLoSChecksPerformed, int32& OutNumberOfAsyncLosCheckRequested, float& OutSightStrength, int32* UserData = nullptr, const FOnPendingVisibilityQueryProcessedDelegate* Delegate = nullptr) override;

	/** Lets go of the trigger and the sights and stands up when a film starts. */
	void DropControls();

	/** For a film: walks calmly straight ahead. */
	void Stroll(bool bOn) { bStrolling = bOn; UpdateMoveSpeed(); }

	/** Faces this way at once, together with the player's view. */
	void Face(double Yaw);

protected:
	virtual void BeginPlay() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USpringArmComponent> CameraArm;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	/** What bullets can hit of the chest and the head when they stick out of the main capsule. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCapsuleComponent> UpperBody;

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

	UPROPERTY(EditAnywhere, Category = "Movement")
	float CrouchSpeed = 230.0f;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float PeekSpeed = 130.0f;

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
	void UpdateStance(float DeltaSeconds);

	/** Moves the camera, the barrel and the upper body to where the stance has them. */
	void PlaceParts();

	/** How high the cover right ahead is, or 0 without any. */
	float MeasureCover() const;

	/** How much of a full lean the walls leave room for. */
	float MeasureLeanRoom(float Direction) const;

	/** A place on the body: this high over the feet and this far to the right. */
	FVector GetBodyPoint(float Height, float Side) const;

	/** With the back to a wall the camera would end up inside the body. */
	void HideFromCloseCamera();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartAim();
	void StopAim();
	void StartSprint();
	void StopSprint();
	void ToggleCrouch();
	void HoldCrouch();
	void ReleaseCrouch();
	void Peek(const FInputActionValue& Value);
	void StopPeek();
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
	TObjectPtr<UInputAction> ToggleCrouchAction;

	UPROPERTY()
	TObjectPtr<UInputAction> HoldCrouchAction;

	UPROPERTY()
	TObjectPtr<UInputAction> PeekAction;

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
	ShooterRules::Stance Stance;
	ShooterRules::Stance StanceSpeed; // change per second
	float PeekInput = 0.0f; // -1 is left and 1 is right
	int32 LastShotCount = 0;
	bool bAiming = false;
	bool bSprinting = false;
	bool bWantsLow = false;
	bool bStrolling = false;
};
