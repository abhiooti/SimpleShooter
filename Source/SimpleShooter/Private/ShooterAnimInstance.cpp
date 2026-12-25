#include "ShooterAnimInstance.h"
#include "HealthComponent.h"
#include "WeaponComponent.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float RunClipSpeed = 500.0f; // cm/s the run clips were animated for

	/** Null if the art has not been imported yet. */
	UAnimSequence* FindClip(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Animations/A_%s.A_%s"), Name, Name);
		return ConstructorHelpers::FObjectFinderOptional<UAnimSequence>(*Path).Get();
	}
}

UShooterAnimInstance::UShooterAnimInstance()
{
	Idle = FindClip(TEXT("Idle"));
	Air = FindClip(TEXT("Air"));
	Fire = FindClip(TEXT("Fire"));
	Reload = FindClip(TEXT("Reload"));
	Death = FindClip(TEXT("Death"));
	for (const TCHAR* Name : { TEXT("Run_F"), TEXT("Run_B"), TEXT("Run_L"), TEXT("Run_R") })
	{
		Moves.Add(FindClip(Name));
	}
}

void UShooterAnimInstance::ChooseClips(float DeltaSeconds)
{
	const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
	const UHealthComponent* Health = Character ? Character->FindComponentByClass<UHealthComponent>() : nullptr;
	const UWeaponComponent* Weapon = Character ? Character->FindComponentByClass<UWeaponComponent>() : nullptr;
	if (!Health || !Weapon)
	{
		return;
	}
	if (!Health->IsAlive())
	{
		SetAimPitch(0.0f);
		PlayBody(Death, 1.0f, false, 0.08f);
		return;
	}

	const FVector Velocity = Character->GetVelocity();
	const float Speed = static_cast<float>(Velocity.Size2D());
	if (Character->GetCharacterMovement()->IsFalling())
	{
		PlayBody(Air, 1.0f, false);
	}
	else if (Speed > 10.0f)
	{
		PlayBody(Moves[DirectionIndex(Velocity, Character->GetActorRotation())], FMath::Max(Speed / RunClipSpeed, 0.5f));
	}
	else
	{
		PlayBody(Idle);
	}

	const bool bShot = Weapon->GetShotsFired() != LastShotCount;
	LastShotCount = Weapon->GetShotsFired();
	if (Weapon->IsReloading() && Reload)
	{
		// The clip always takes as long as the reload does.
		PlayUpper(Reload, Reload->GetPlayLength() / Weapon->ReloadSeconds, false);
	}
	else if (Weapon->SecondsSinceLastShot() < 0.35f)
	{
		PlayUpper(Fire, 1.0f, false, 0.03f, bShot);
	}

	const float Pitch = static_cast<float>(FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch));
	SetAimPitch(FMath::Clamp(Pitch, -50.0f, 50.0f));
}
