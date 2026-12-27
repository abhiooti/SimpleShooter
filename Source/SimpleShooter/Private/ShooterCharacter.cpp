#include "ShooterCharacter.h"
#include "BattleEffects.h"
#include "CharacterArt.h"
#include "CinematicDirector.h"
#include "GameSounds.h"
#include "HealthComponent.h"
#include "ShooterAnimInstance.h"
#include "ShooterGameMode.h"
#include "WeaponComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float StrollSpeed = 170.0f;
	constexpr double LoudLandingSpeed = 900.0;

	constexpr float CrouchedHalfHeight = 56.0f;  // lower than a crate
	constexpr float StanceSeconds = 0.1f;        // of easing in and out
	constexpr float DyingStanceSeconds = 0.3f;   // the fall takes over
	constexpr double CameraHeight = 96.0;        // of the arm, over the feet
	constexpr double CameraCrouchDrop = 28.0;
	constexpr double CoverReach = 150.0;
	constexpr double CoverProbeHeight = 65.0;
	constexpr double TallestCover = 200.0;
	constexpr float HeadRadius = 14.0f;
	constexpr float UpperBodyHalfHeight = 33.0f;

	// How far the camera is to the right of the character.
	constexpr double CameraSide = 60.0;
	constexpr double CameraSidePeekingLeft = -66.0;
	constexpr double CameraSidePeekingRight = 92.0;
}

AShooterCharacter::AShooterCharacter()
{
	PrimaryActorTick.bCanEverTick = true; // for the aim zoom and the recoil

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); // so bullets can hit it
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -96.0), FRotator(0.0, -90.0, 0.0)); // crouching goes by this

	// Face where the camera looks, so the gun and the crosshair always agree.
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxAcceleration = 1700.0f; // a person needs a moment to get going and to stop
	GetCharacterMovement()->BrakingDecelerationWalking = 1500.0f;
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	GetCharacterMovement()->SetCrouchedHalfHeight(CrouchedHalfHeight);

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(RootComponent);
	CameraArm->TargetArmLength = HipArmLength;
	CameraArm->SocketOffset = FVector(0.0, CameraSide, 70.0); // over the right shoulder
	CameraArm->bUsePawnControlRotation = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);

	UpperBody = CreateDefaultSubobject<UCapsuleComponent>(TEXT("UpperBody"));
	UpperBody->SetupAttachment(RootComponent);
	UpperBody->InitCapsuleSize(HeadRadius, UpperBodyHalfHeight);
	UpperBody->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UpperBody->SetCollisionResponseToAllChannels(ECR_Ignore);
	UpperBody->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	UpperBody->SetGenerateOverlapEvents(false);
	UpperBody->SetCanEverAffectNavigation(false);

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(RootComponent);
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetRelativeScale3D(FVector(0.7, 0.7, 1.85));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (BodyMesh.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(BodyMesh.Object);
	}

	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));

	Weapon = CreateDefaultSubobject<UWeaponComponent>(TEXT("Weapon"));
	Weapon->SetupAttachment(RootComponent);
	PlaceParts();
}

void AShooterCharacter::BeginPlay()
{
	Super::BeginPlay();
	CharacterArt::Dress(*this, UShooterAnimInstance::StaticClass(), *Weapon, *PlaceholderBody);
	Health->OnDied.AddDynamic(this, &AShooterCharacter::HandleDeath);
	UpdateMoveSpeed();
}

void AShooterCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float TargetLength = bAiming ? AimArmLength : HipArmLength;
	CameraArm->TargetArmLength = FMath::FInterpTo(CameraArm->TargetArmLength, TargetLength, DeltaSeconds, AimZoomSpeed);
	UpdateStance(DeltaSeconds);
	UpdateRecoil(DeltaSeconds);
	HideFromCloseCamera();
	if (bStrolling)
	{
		AddMovementInput(GetActorForwardVector(), 1.0f, true); // films switch off the player's own input
	}
}

void AShooterCharacter::Face(double Yaw)
{
	const FRotator Turn(0.0, Yaw, 0.0);
	SetActorRotation(Turn);
	if (Controller)
	{
		Controller->SetControlRotation(Turn);
	}
}

void AShooterCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (-GetCharacterMovement()->Velocity.Z < LoudLandingSpeed)
	{
		return;
	}
	GameSounds::PlayAt(this, TEXT("Land"), Hit.ImpactPoint);
	if (ABattleEffects* Effects = ABattleEffects::Get(this))
	{
		Effects->ShowDustRing(Hit.ImpactPoint, 45.0, 16, 420.0);
	}
	const AShooterGameMode* GameMode = GetWorld()->GetAuthGameMode<AShooterGameMode>();
	if (ACinematicDirector* Director = GameMode ? GameMode->GetDirector() : nullptr)
	{
		Director->AddShake(0.9f);
	}
}

void AShooterCharacter::UpdateStance(float DeltaSeconds)
{
	UCharacterMovementComponent* Legs = GetCharacterMovement();
	const bool bOnGround = Legs->IsMovingOnGround();
	if (bWantsLow && bOnGround)
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}
	const bool bLow = Legs->IsCrouching();
	const bool bUp = Weapon->IsRaised() && !Weapon->IsReloading();
	Weapon->SetCrouched(bLow);

	// Hidden behind low cover until the rifle comes up, and then only as high as it has to be. Around the side it stays low.
	const bool bPeeking = PeekInput != 0.0f && bOnGround && !(bSprinting && !bAiming);
	ShooterRules::Stance Wanted;
	Wanted.Lean = bPeeking ? PeekInput * MeasureLeanRoom(PeekInput) : 0.0f;
	Weapon->HoldBack(bPeeking && FMath::Abs(Wanted.Lean - Stance.Lean) > 0.3f);
	if (bLow)
	{
		Wanted.Crouch = bUp && !bPeeking ? ShooterRules::Stance::CrouchToShootOver(MeasureCover()) : 1.0f;
		Wanted.Duck = bUp || bPeeking ? 0.0f : 1.0f;
	}
	const float Seconds = Health->IsAlive() ? StanceSeconds : DyingStanceSeconds;
	FMath::CriticallyDampedSmoothing(Stance.Crouch, StanceSpeed.Crouch, Wanted.Crouch, 0.0f, DeltaSeconds, Seconds);
	FMath::CriticallyDampedSmoothing(Stance.Duck, StanceSpeed.Duck, Wanted.Duck, 0.0f, DeltaSeconds, Seconds);
	FMath::CriticallyDampedSmoothing(Stance.Lean, StanceSpeed.Lean, Wanted.Lean, 0.0f, DeltaSeconds, Seconds);
	PlaceParts();
}

void AShooterCharacter::PlaceParts()
{
	// The capsule shrinks at once when crouching starts, so everything is measured from the feet.
	const double HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	CameraArm->SetRelativeLocation(FVector(0.0, 0.0, CameraHeight - CameraCrouchDrop * Stance.Crouch - HalfHeight));
	CameraArm->SocketOffset.Y = FMath::Lerp(CameraSide, Stance.Lean < 0.0f ? CameraSidePeekingLeft : CameraSidePeekingRight, static_cast<double>(FMath::Abs(Stance.Lean)));
	Weapon->SetRelativeLocation(FVector(50.0, Stance.BarrelSide(), Stance.BarrelHeight() - HalfHeight)); // on the line of the barrel

	const FVector Chest(0.0, Stance.ChestSide(), Stance.ChestHeight() - HalfHeight);
	const FVector Head(0.0, Stance.HeadSide(), Stance.HeadHeight() - HalfHeight);
	UpperBody->SetRelativeLocationAndRotation((Chest + Head) * 0.5, FRotationMatrix::MakeFromZX(Head - Chest, FVector::XAxisVector).Rotator());
	PlaceholderBody->SetRelativeScale3D(FVector(0.7, 0.7, HalfHeight * 0.0193));
}

void AShooterCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	PlaceParts();
}

void AShooterCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	GetMesh()->UpdateComponentToWorld(); // the engine only writes the new height down, and the dead no longer move
	PlaceParts();
}

FVector AShooterCharacter::GetBodyPoint(float Height, float Side) const
{
	return GetActorTransform().TransformPosition(FVector(0.0, Side, Height - GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
}

float AShooterCharacter::MeasureCover() const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Cover), false, this);
	const FVector Ahead = GetActorForwardVector();
	const FVector Chest = GetBodyPoint(CoverProbeHeight, 0.0f);
	FHitResult Front, Top;
	if (!GetWorld()->LineTraceSingleByChannel(Front, Chest, Chest + Ahead * CoverReach, ECC_Visibility, Params))
	{
		return 0.0f;
	}
	const FVector Inside = Front.ImpactPoint + Ahead * 8.0;
	const FVector Above = Inside + FVector(0.0, 0.0, TallestCover - CoverProbeHeight);
	return GetWorld()->LineTraceSingleByChannel(Top, Above, Inside, ECC_Visibility, Params) ? static_cast<float>(TallestCover - Top.Distance) : 0.0f;
}

float AShooterCharacter::MeasureLeanRoom(float Direction) const
{
	ShooterRules::Stance Full = Stance;
	Full.Lean = FMath::Sign(Direction);
	const FVector Start = GetBodyPoint(Full.HeadHeight(), 0.0f);
	const FVector End = GetBodyPoint(Full.HeadHeight(), Full.HeadSide());
	FHitResult Wall;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(LeanRoom), false, this);
	return GetWorld()->SweepSingleByChannel(Wall, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(HeadRadius), Params) ? Wall.Time : 1.0f;
}

bool AShooterCharacter::FindOpenPart(const FVector& From, const AActor* Viewer, FVector& OutPart) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OpenPart), false, this);
	Params.AddIgnoredActor(Viewer);
	for (const FVector& Part : { GetActorLocation(), GetBodyPoint(Stance.ChestHeight(), Stance.ChestSide()), GetBodyPoint(Stance.HeadHeight(), Stance.HeadSide()) })
	{
		if (!GetWorld()->LineTraceTestByChannel(From, Part, ECC_Visibility, Params))
		{
			OutPart = Part;
			return true;
		}
	}
	return false;
}

UAISense_Sight::EVisibilityResult AShooterCharacter::CanBeSeenFrom(const FCanBeSeenFromContext& Context, FVector& OutSeenLocation, int32& OutNumberOfLoSChecksPerformed, int32& OutNumberOfAsyncLosCheckRequested, float& OutSightStrength, int32* UserData, const FOnPendingVisibilityQueryProcessedDelegate* Delegate)
{
	FVector Part;
	const bool bSeen = FindOpenPart(Context.ObserverLocation, Context.IgnoreActor, Part);
	OutNumberOfLoSChecksPerformed = 3;
	OutSeenLocation = GetActorLocation(); // where to go to find the player, which is not where the head is
	OutSightStrength = bSeen ? 1.0f : 0.0f;
	return bSeen ? UAISense_Sight::EVisibilityResult::Visible : UAISense_Sight::EVisibilityResult::NotVisible;
}

void AShooterCharacter::UpdateRecoil(float DeltaSeconds)
{
	if (Weapon->GetShotsFired() != LastShotCount)
	{
		LastShotCount = Weapon->GetShotsFired();
		const float Strength = bAiming ? 0.65f : 1.0f;
		KickSpeed += FRotator(14.0, FMath::FRandRange(-5.0, 5.0), FMath::FRandRange(-7.0, 7.0)) * Strength;
	}
	// A spring pulls the view back to where the player looks.
	DeltaSeconds = FMath::Min(DeltaSeconds, 1.0f / 30.0f);
	KickSpeed += (Kick * -260.0 + KickSpeed * -24.0) * DeltaSeconds;
	Kick += KickSpeed * DeltaSeconds;
	Camera->SetRelativeRotation(Kick);
}

void AShooterCharacter::HideFromCloseCamera()
{
	const FVector Away = Camera->GetComponentLocation() - GetActorLocation();
	const bool bClose = Away.Size2D() < 75.0 && FMath::Abs(Away.Z) < 130.0;
	TInlineComponentArray<UMeshComponent*> Parts(this);
	for (UMeshComponent* Part : Parts)
	{
		Part->SetOwnerNoSee(bClose); // the shadow stays, and films have a camera of their own
	}
}

void AShooterCharacter::CreateInputActions()
{
	// Built in code instead of as assets, so the whole project can be read as text.
	const auto MakeAction = [this](EInputActionValueType ValueType)
	{
		UInputAction* Action = NewObject<UInputAction>(this);
		Action->ValueType = ValueType;
		return Action;
	};
	MoveAction = MakeAction(EInputActionValueType::Axis2D);
	LookAction = MakeAction(EInputActionValueType::Axis2D);
	JumpAction = MakeAction(EInputActionValueType::Boolean);
	SprintAction = MakeAction(EInputActionValueType::Boolean);
	ToggleCrouchAction = MakeAction(EInputActionValueType::Boolean);
	HoldCrouchAction = MakeAction(EInputActionValueType::Boolean);
	PeekAction = MakeAction(EInputActionValueType::Axis1D);
	AimAction = MakeAction(EInputActionValueType::Boolean);
	FireAction = MakeAction(EInputActionValueType::Boolean);
	ReloadAction = MakeAction(EInputActionValueType::Boolean);
	RestartAction = MakeAction(EInputActionValueType::Boolean);

	InputMapping = NewObject<UInputMappingContext>(this);

	// A key gives X = 1. Swizzle moves that to Y (forward), and Negate flips the direction.
	const auto MapMoveKey = [this](const FKey& Key, bool bForwardAxis, bool bNegative)
	{
		FEnhancedActionKeyMapping& Mapping = InputMapping->MapKey(MoveAction, Key);
		if (bForwardAxis)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(InputMapping));
		}
		if (bNegative)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(InputMapping));
		}
	};
	MapMoveKey(EKeys::W, true, false);
	MapMoveKey(EKeys::S, true, true);
	MapMoveKey(EKeys::D, false, false);
	MapMoveKey(EKeys::A, false, true);

	InputMapping->MapKey(LookAction, EKeys::Mouse2D);
	InputMapping->MapKey(JumpAction, EKeys::SpaceBar);
	InputMapping->MapKey(SprintAction, EKeys::LeftShift);
	InputMapping->MapKey(ToggleCrouchAction, EKeys::C);
	InputMapping->MapKey(HoldCrouchAction, EKeys::LeftControl);
	InputMapping->MapKey(PeekAction, EKeys::E);
	InputMapping->MapKey(PeekAction, EKeys::Q).Modifiers.Add(NewObject<UInputModifierNegate>(InputMapping));
	InputMapping->MapKey(AimAction, EKeys::RightMouseButton);
	InputMapping->MapKey(FireAction, EKeys::LeftMouseButton);
	InputMapping->MapKey(ReloadAction, EKeys::R);
	InputMapping->MapKey(RestartAction, EKeys::Enter);
}

void AShooterCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	CreateInputActions();

	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
	{
		InputSubsystem->AddMappingContext(InputMapping, 0);
	}

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AShooterCharacter::Move);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AShooterCharacter::Look);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AShooterCharacter::StartJump);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	Input->BindAction(SprintAction, ETriggerEvent::Started, this, &AShooterCharacter::StartSprint);
	Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AShooterCharacter::StopSprint);
	Input->BindAction(ToggleCrouchAction, ETriggerEvent::Started, this, &AShooterCharacter::ToggleCrouch);
	Input->BindAction(HoldCrouchAction, ETriggerEvent::Started, this, &AShooterCharacter::HoldCrouch);
	Input->BindAction(HoldCrouchAction, ETriggerEvent::Completed, this, &AShooterCharacter::ReleaseCrouch);
	Input->BindAction(PeekAction, ETriggerEvent::Triggered, this, &AShooterCharacter::Peek);
	Input->BindAction(PeekAction, ETriggerEvent::Completed, this, &AShooterCharacter::StopPeek);
	Input->BindAction(AimAction, ETriggerEvent::Started, this, &AShooterCharacter::StartAim);
	Input->BindAction(AimAction, ETriggerEvent::Completed, this, &AShooterCharacter::StopAim);
	Input->BindAction(FireAction, ETriggerEvent::Started, this, &AShooterCharacter::StartFire);
	Input->BindAction(FireAction, ETriggerEvent::Completed, this, &AShooterCharacter::StopFire);
	Input->BindAction(ReloadAction, ETriggerEvent::Started, this, &AShooterCharacter::ReloadWeapon);
	Input->BindAction(RestartAction, ETriggerEvent::Started, this, &AShooterCharacter::RestartMatch);
}

void AShooterCharacter::Move(const FInputActionValue& Value)
{
	if (!Health->IsAlive())
	{
		return;
	}
	// Only the yaw matters: looking down must not push the character into the floor.
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotationMatrix YawMatrix(FRotator(0.0, GetControlRotation().Yaw, 0.0));
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), Axis.X);
}

void AShooterCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>() * LookSensitivity;
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}

void AShooterCharacter::StartAim()
{
	bAiming = true;
	Weapon->SetAiming(true);
	UpdateMoveSpeed();
}

void AShooterCharacter::StopAim()
{
	bAiming = false;
	Weapon->SetAiming(false);
	UpdateMoveSpeed();
}

bool AShooterCharacter::SkippedFilm() const
{
	const AShooterGameMode* GameMode = GetWorld()->GetAuthGameMode<AShooterGameMode>();
	if (!GameMode || !GameMode->IsFilmPlaying())
	{
		return false;
	}
	GameMode->SkipFilm();
	return true;
}

void AShooterCharacter::StartJump()
{
	if (SkippedFilm())
	{
		return;
	}
	if (bWantsLow)
	{
		bWantsLow = false; // the first press only stands up
		return;
	}
	Jump();
}

void AShooterCharacter::DropControls()
{
	Weapon->StopFire(true);
	StopAim();
	StopSprint();
	StopJumping();
	StopPeek();
	bWantsLow = false;
	UnCrouch();
	if (GetCharacterMovement()->IsCrouching())
	{
		GetCharacterMovement()->UnCrouch(); // now, because a film measures from the feet and the dead no longer move
	}
}

void AShooterCharacter::StartSprint()
{
	bSprinting = true;
	bWantsLow = false;
	UpdateMoveSpeed();
}

void AShooterCharacter::StopSprint()
{
	bSprinting = false;
	UpdateMoveSpeed();
}

void AShooterCharacter::ToggleCrouch()
{
	if (Health->IsAlive())
	{
		bWantsLow = !bWantsLow;
	}
}

void AShooterCharacter::HoldCrouch()
{
	bWantsLow = Health->IsAlive();
}

void AShooterCharacter::ReleaseCrouch()
{
	bWantsLow = false;
}

void AShooterCharacter::Peek(const FInputActionValue& Value)
{
	PeekInput = Health->IsAlive() ? Value.Get<float>() : 0.0f;
	UpdateMoveSpeed();
}

void AShooterCharacter::StopPeek()
{
	PeekInput = 0.0f;
	UpdateMoveSpeed();
}

void AShooterCharacter::UpdateMoveSpeed()
{
	if (bStrolling)
	{
		GetCharacterMovement()->MaxWalkSpeed = StrollSpeed;
		return;
	}
	// Aiming wins over sprinting, and sprinting wins over peeking.
	const bool bPeeking = PeekInput != 0.0f;
	const float Speed = bAiming ? AimWalkSpeed : (bSprinting ? SprintSpeed : WalkSpeed);
	GetCharacterMovement()->MaxWalkSpeed = bPeeking && (bAiming || !bSprinting) ? PeekSpeed : Speed;
	GetCharacterMovement()->MaxWalkSpeedCrouched = bPeeking ? PeekSpeed : FMath::Min(CrouchSpeed, Speed);
}

void AShooterCharacter::StartFire()
{
	if (!SkippedFilm() && Health->IsAlive())
	{
		Weapon->StartFire();
	}
}

void AShooterCharacter::StopFire()
{
	Weapon->StopFire();
}

void AShooterCharacter::ReloadWeapon()
{
	if (!SkippedFilm() && Health->IsAlive())
	{
		Weapon->Reload();
	}
}

void AShooterCharacter::RestartMatch()
{
	if (AShooterGameMode* GameMode = GetWorld()->GetAuthGameMode<AShooterGameMode>())
	{
		GameMode->RestartIfMatchOver();
	}
}

void AShooterCharacter::HandleDeath(AActor* Victim, AController* Killer)
{
	DropControls();
	CharacterArt::Fall(*this, Killer);
	GetCharacterMovement()->DisableMovement();
}
