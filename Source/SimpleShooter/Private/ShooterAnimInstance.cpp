#include "ShooterAnimInstance.h"
#include "BattleEffects.h"
#include "GameSounds.h"
#include "ShooterCharacter.h"
#include "WeaponComponent.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	constexpr float WalkClipSpeed = 300.0f; // cm/s that the clips were recorded at
	constexpr float RunClipSpeed = 600.0f;
	constexpr double FarthestTwist = 60.0;  // degrees between hips and chest before the feet have to follow
	constexpr double TurnSpeed = 260.0;     // degrees per second
	constexpr float TurnStepsPerSecond = 1.7f;
	constexpr double HardLandingSpeed = 900.0; // a jump lands at about 420

	// When the left hand is off the rifle in the reload clip.
	constexpr double HandLeaves = 0.08;
	constexpr double HandReturns = 1.82;

	const TCHAR* Directions[] = { TEXT("Fwd"), TEXT("Fwd_Right"), TEXT("Right"), TEXT("Bwd_Right"), TEXT("Bwd"), TEXT("Bwd_Left"), TEXT("Left"), TEXT("Fwd_Left") };
}

void UShooterAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	if (Aim)
	{
		return;
	}
	Aim = LoadClip(TEXT("Rifle/MF_Rifle_Idle_ADS"));
	Fire = LoadClip(TEXT("Rifle/MM_Rifle_Fire"));
	Reload = LoadClip(TEXT("Rifle/MM_Rifle_Reload"));
	JumpUp = LoadClip(TEXT("Rifle/Jump/MM_Rifle_Jump_Start"));
	Falling = LoadClip(TEXT("Rifle/Jump/MM_Rifle_Jump_Fall_Loop"));
	SoftLanding = LoadClip(TEXT("Rifle/Jump/MM_Rifle_Jump_RecoveryAdditive"));
	HardLanding = LoadClip(TEXT("Rifle/Jump/MM_Rifle_Jump_Fall_Land"));
	for (const TCHAR* Direction : Directions)
	{
		Walk.Add(LoadClip(*FString::Printf(TEXT("Rifle/Walk/MF_Rifle_Walk_%s"), Direction)));
		Run.Add(LoadClip(*FString::Printf(TEXT("Rifle/Jog/MF_Rifle_Jog_%s"), Direction)));
	}
	for (const TCHAR* Name : { TEXT("Lgt_01"), TEXT("Lgt_02"), TEXT("Lgt_03"), TEXT("Lgt_04") })
	{
		LightHits.Add(LoadClip(*FString::Printf(TEXT("Rifle/HitReact/MM_HitReact_Front_%s"), Name)));
	}
	for (const TCHAR* Name : { TEXT("Med_01"), TEXT("Med_02"), TEXT("Hvy_01") })
	{
		HardHits.Add(LoadClip(*FString::Printf(TEXT("Rifle/HitReact/MM_HitReact_Front_%s"), Name)));
	}
	for (const TCHAR* Name : { TEXT("Front_01"), TEXT("Front_02"), TEXT("Front_03") })
	{
		FallBack.Add(LoadClip(*FString::Printf(TEXT("Death/MM_Death_%s"), Name)));
	}
	FallForward = LoadClip(TEXT("Death/MM_Death_Back_01"));
}

void UShooterAnimInstance::Flinch(const FVector& Along, bool bHard)
{
	const TArray<TObjectPtr<UAnimSequence>>& Hits = bHard ? HardHits : LightHits;
	PlayFlinch(Hits[FMath::RandHelper(Hits.Num())]);
}

void UShooterAnimInstance::Die(const FVector& Along)
{
	bDead = true;
	const bool bFromBehind = FVector::DotProduct(Along, GetOwningActor()->GetActorForwardVector()) > 0.0;
	SetAimPitch(0.0f);
	SetLegYaw(0.0f);
	SetGripWeight(0.0f);
	PlayBody(bFromBehind ? FallForward : FallBack[FMath::RandHelper(FallBack.Num())], 1.0f, false, 0.07f, true, true);
}

void UShooterAnimInstance::OnFootDown(bool bLeft)
{
	const AActor* Body = GetOwningActor();
	const float Speed = static_cast<float>(Body->GetVelocity().Size2D());
	const AShooterCharacter* Player = Cast<AShooterCharacter>(Body);
	const float Care = Player && Player->GetStance().Crouch > 0.5f ? 0.5f : 1.0f; // crouching is quieter
	const float Strength = FMath::GetMappedRangeValueClamped(FVector2f(150.0f, 600.0f), FVector2f(0.35f, 1.0f), Speed) * Care;
	const FVector Foot = GetSkelMeshComponent()->GetSocketLocation(bLeft ? TEXT("ball_l") : TEXT("ball_r"));
	GameSounds::PlayAt(Body, TEXT("Step"), Foot, Strength);
	if (ABattleEffects* Effects = Speed > 350.0f ? ABattleEffects::Get(Body) : nullptr)
	{
		Effects->ShowStep(Foot, Strength);
	}
}

void UShooterAnimInstance::ChooseClips(float DeltaSeconds)
{
	const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
	const UWeaponComponent* Weapon = Character ? Character->FindComponentByClass<UWeaponComponent>() : nullptr;
	if (!Weapon || !Aim)
	{
		return;
	}
	if (!bReady)
	{
		bReady = true;
		LearnGrip(Aim);
		LastYaw = Character->GetActorRotation().Yaw;
		LastShotCount = Weapon->GetShotsFired();
	}
	const AShooterCharacter* Player = Cast<AShooterCharacter>(Character); // the enemies always stand
	const ShooterRules::Stance Stance = Player ? Player->GetStance() : ShooterRules::Stance();
	SetStance(Stance);
	if (bDead)
	{
		StopStrides(DeltaSeconds * 3.0f);
		return;
	}

	const FVector Velocity = Character->GetVelocity();
	const float Speed = static_cast<float>(Velocity.Size2D());
	const bool bFalling = Character->GetCharacterMovement()->IsFalling();
	const bool bMoving = !bFalling && Speed > 15.0f;
	if (bWasFalling && !bFalling)
	{
		bLandingHard = FallSpeed > HardLandingSpeed;
		if (bLandingHard)
		{
			PlayBody(HardLanding, 0.8f, false, 0.05f, true);
		}
		else
		{
			PlayFlinch(SoftLanding); // the knees give a little
			GameSounds::PlayAt(Character, TEXT("Step"), Character->GetNavAgentLocation(), 1.6f);
		}
	}
	bWasFalling = bFalling;
	FallSpeed = -Velocity.Z;
	bLandingHard &= !bFalling && !bMoving && !IsBodyOver();

	if (bFalling)
	{
		PlayBody(Velocity.Z > 80.0 ? JumpUp : Falling, 1.0f, Velocity.Z <= 80.0, 0.18f);
		StopStrides(DeltaSeconds);
	}
	else if (!bLandingHard)
	{
		PlayBody(Aim, 1.0f, true, 0.2f);
	}

	if (bMoving)
	{
		const double Angle = FRotator::NormalizeAxis(Velocity.Rotation().Yaw - Character->GetActorRotation().Yaw);
		PlayStrides(Walk, WalkClipSpeed, Run, RunClipSpeed, Angle, Speed, DeltaSeconds);
	}
	TurnLegs(*Character, !bMoving && !bFalling, DeltaSeconds);

	if (Weapon->IsReloading())
	{
		// The clip always takes as long as the reload does.
		PlayUpper(Reload, Reload ? Reload->GetPlayLength() / Weapon->ReloadSeconds : 1.0f, false, 0.12f);
	}
	else if (bMoving && (Weapon->IsRaised() || Stance.Crouch > 0.3f))
	{
		PlayUpper(Aim, 1.0f, true, 0.1f); // a run carries the rifle low, so the arms need their own clip to aim or to stay off the ground in a crouch
	}
	if (Weapon->GetShotsFired() != LastShotCount)
	{
		LastShotCount = Weapon->GetShotsFired();
		PlayRecoil(Fire);
	}
	HoldRifle(*Weapon, DeltaSeconds);

	const float Pitch = static_cast<float>(FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch));
	SetAimPitch((bMoving || Stance.Duck > 0.5f) && !Weapon->IsRaised() ? Pitch * 0.35f : FMath::Clamp(Pitch, -55.0f, 55.0f));
}

void UShooterAnimInstance::HoldRifle(const UWeaponComponent& Weapon, float DeltaSeconds)
{
	const double Time = GetUpperTime();
	const bool bHandAway = Weapon.IsReloading() && Time > HandLeaves && Time < HandReturns;
	GripWeight = FMath::FInterpConstantTo(GripWeight, bHandAway ? 0.0f : 1.0f, DeltaSeconds, 8.0f);
	SetGripWeight(FMath::SmoothStep(0.0f, 1.0f, GripWeight));
}

void UShooterAnimInstance::TurnLegs(const ACharacter& Character, bool bStanding, float DeltaSeconds)
{
	const double Yaw = Character.GetActorRotation().Yaw;
	const double Turned = FRotator::NormalizeAxis(Yaw - LastYaw);
	LastYaw = Yaw;
	if (!bStanding)
	{
		bTurning = false;
		LegYaw = FMath::FInterpTo(LegYaw, 0.0, DeltaSeconds, 10.0);
		SetLegYaw(static_cast<float>(LegYaw));
		return;
	}

	// The feet stay where they are while the chest looks around, until the twist gets too far.
	LegYaw -= Turned;
	bTurning = bTurning ? FMath::Abs(LegYaw) > 2.0 : FMath::Abs(LegYaw) > FarthestTwist;
	if (bTurning)
	{
		PlayTurn(Walk[LegYaw < 0.0 ? 2 : 6], 0.55f, TurnStepsPerSecond, DeltaSeconds);
		LegYaw = FMath::FInterpConstantTo(LegYaw, 0.0, DeltaSeconds, TurnSpeed);
	}
	else
	{
		StopStrides(DeltaSeconds);
	}
	LegYaw = FMath::Clamp(LegYaw, -FarthestTwist * 1.5, FarthestTwist * 1.5);
	SetLegYaw(static_cast<float>(LegYaw));
}
