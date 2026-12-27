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
}

AShooterCharacter::AShooterCharacter()
{
	PrimaryActorTick.bCanEverTick = true; // for the aim zoom and the recoil

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); // so bullets can hit it

	// Face where the camera looks, so the gun and the crosshair always agree.
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxAcceleration = 1700.0f; // a person needs a moment to get going and to stop
	GetCharacterMovement()->BrakingDecelerationWalking = 1500.0f;

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(RootComponent);
	CameraArm->TargetArmLength = HipArmLength;
	CameraArm->SocketOffset = FVector(0.0, 60.0, 70.0); // over the right shoulder
	CameraArm->bUsePawnControlRotation = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);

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
	Weapon->SetRelativeLocation(FVector(50.0, 17.0, 54.0)); // on the line of the barrel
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
	if (!SkippedFilm())
	{
		Jump();
	}
}

void AShooterCharacter::DropControls()
{
	Weapon->StopFire(true);
	StopAim();
	StopSprint();
	StopJumping();
}

void AShooterCharacter::StartSprint()
{
	bSprinting = true;
	UpdateMoveSpeed();
}

void AShooterCharacter::StopSprint()
{
	bSprinting = false;
	UpdateMoveSpeed();
}

void AShooterCharacter::UpdateMoveSpeed()
{
	if (bStrolling)
	{
		GetCharacterMovement()->MaxWalkSpeed = StrollSpeed;
		return;
	}
	// Aiming wins over sprinting.
	GetCharacterMovement()->MaxWalkSpeed = bAiming ? AimWalkSpeed : (bSprinting ? SprintSpeed : WalkSpeed);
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
