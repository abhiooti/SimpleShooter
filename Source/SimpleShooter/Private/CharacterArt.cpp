#include "CharacterArt.h"
#include "ClipAnimInstance.h"
#include "GameSounds.h"
#include "ShooterAnimInstance.h"
#include "WeaponComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"

namespace
{
	constexpr float LimpAfterSeconds = 0.38f; // the animation starts the fall and physics finishes it
	constexpr float GroundAfterSeconds = 0.75f;
	const FName ChestBone(TEXT("spine_03"));

	void GoLimp(ACharacter& Character, const FVector& Push)
	{
		USkeletalMeshComponent* Body = Character.GetMesh();
		Body->SetCollisionProfileName(TEXT("Ragdoll"));
		Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Body->SetAllBodiesSimulatePhysics(true);
		Body->WakeAllRigidBodies();
		Body->AddImpulse(Push, ChestBone, true);
	}
}

void CharacterArt::Dress(ACharacter& Character, TSubclassOf<UAnimInstance> AnimClass, UWeaponComponent& Weapon, UStaticMeshComponent& Placeholder)
{
	USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Model)
	{
		return;
	}

	USkeletalMeshComponent* Body = Character.GetMesh();
	Body->SetSkeletalMeshAsset(Model);
	Body->SetAnimInstanceClass(AnimClass);
	// The mannequin stands on its feet and faces +Y. The capsule's centre is 96 cm up and faces +X.
	Body->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -96.0), FRotator(0.0, -90.0, 0.0));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision); // the capsule takes the hits
	Body->SetBoundsScale(1.6f); // a fall leaves the usual bounds, and what is outside them may not be drawn
	Placeholder.SetVisibility(false);
	Weapon.AttachModel(*Body);
}

void CharacterArt::Paint(ACharacter& Character, const FLinearColor& Color, float Glow)
{
	USkeletalMeshComponent* Body = Character.GetMesh();
	for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Look = Body->CreateDynamicMaterialInstance(Slot))
		{
			Look->SetVectorParameterValue(TEXT("Paint Tint"), Color);
			Look->SetScalarParameterValue(TEXT("EmissivePower"), Glow);
		}
	}
}

void CharacterArt::TakeHit(ACharacter& Character, const FVector& Along, bool bHard)
{
	GameSounds::PlayAt(&Character, TEXT("Hurt"), Character.GetPawnViewLocation());
	if (UShooterAnimInstance* Body = Cast<UShooterAnimInstance>(Character.GetMesh()->GetAnimInstance()))
	{
		Body->Flinch(Along, bHard);
	}
}

void CharacterArt::Fall(ACharacter& Character, const AController* Killer)
{
	GameSounds::PlayAt(&Character, TEXT("Death"), Character.GetPawnViewLocation());
	UShooterAnimInstance* Body = Cast<UShooterAnimInstance>(Character.GetMesh()->GetAnimInstance());
	if (!Body)
	{
		return;
	}
	const APawn* Shooter = Killer ? Killer->GetPawn() : nullptr;
	const FVector Along = Shooter ? Character.GetActorLocation() - Shooter->GetActorLocation() : -Character.GetActorForwardVector();
	Body->Die(Along);
	FTimerHandle Limp, Ground;
	const FVector Push = Along.GetSafeNormal2D() * 160.0 + Character.GetVelocity() * 0.5;
	Character.GetWorldTimerManager().SetTimer(Limp, FTimerDelegate::CreateWeakLambda(&Character, [&Character, Push] { GoLimp(Character, Push); }), LimpAfterSeconds, false);
	Character.GetWorldTimerManager().SetTimer(Ground, FTimerDelegate::CreateWeakLambda(&Character, [&Character]
	{
		GameSounds::PlayAt(&Character, TEXT("Fall"), Character.GetMesh()->GetBoneLocation(ChestBone));
	}), GroundAfterSeconds, false);
}

void CharacterArt::PlayScene(ACharacter& Character, const TCHAR* Name, bool bLoop, float FadeSeconds, double StartTime)
{
	if (UClipAnimInstance* Actor = Cast<UClipAnimInstance>(Character.GetMesh()->GetAnimInstance()))
	{
		Actor->PlayScene(Name, bLoop, FadeSeconds, StartTime);
	}
}

void CharacterArt::StopScene(ACharacter& Character)
{
	if (UClipAnimInstance* Actor = Cast<UClipAnimInstance>(Character.GetMesh()->GetAnimInstance()))
	{
		Actor->StopScene();
	}
}
