#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

class ACharacter;
class UAnimInstance;
class UStaticMeshComponent;

namespace CharacterArt
{
	/**
	 * Gives the character its model and animations, and hides the placeholder shapes.
	 * Keeps the placeholders if the art has not been imported (see Art/README.md). Call it in a constructor.
	 */
	SIMPLESHOOTER_API void SetUp(ACharacter& Character, const TCHAR* MeshName, TSubclassOf<UAnimInstance> AnimClass, TConstArrayView<UStaticMeshComponent*> Placeholders);

	/** Acts out a clip for a film. StopScene gives the body back to the game. */
	void PlayScene(ACharacter& Character, const TCHAR* Name, bool bLoop = false, float FadeSeconds = 0.0f, double StartTime = 0.0);
	void StopScene(ACharacter& Character);
}
