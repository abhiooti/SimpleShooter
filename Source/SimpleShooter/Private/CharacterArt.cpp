#include "CharacterArt.h"
#include "ClipAnimInstance.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"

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

void CharacterArt::SetUp(ACharacter& Character, const TCHAR* MeshName, TSubclassOf<UAnimInstance> AnimClass, TConstArrayView<UStaticMeshComponent*> Placeholders)
{
	const FString Path = FString::Printf(TEXT("/Game/Characters/%s.%s"), MeshName, MeshName);
	USkeletalMesh* Model = ConstructorHelpers::FObjectFinderOptional<USkeletalMesh>(*Path).Get();
	if (!Model)
	{
		return;
	}

	USkeletalMeshComponent* Mesh = Character.GetMesh();
	Mesh->SetSkeletalMeshAsset(Model);
	Mesh->SetAnimInstanceClass(AnimClass);
	// The model stands on its feet and faces +Y. The capsule's centre is 96 cm up and faces +X.
	Mesh->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -96.0), FRotator(0.0, -90.0, 0.0));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // the capsule takes the hits
	for (UStaticMeshComponent* Placeholder : Placeholders)
	{
		Placeholder->SetVisibility(false);
	}
}
