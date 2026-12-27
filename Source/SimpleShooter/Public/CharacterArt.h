#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

class ACharacter;
class AController;
class UAnimInstance;
class UStaticMeshComponent;
class UWeaponComponent;

/** The look of Unreal's mannequin, for the player and the enemies. */
namespace CharacterArt
{
	/**
	 * Gives the character the mannequin, its animations and a rifle, and hides the placeholder shape.
	 * Keeps the placeholder if the art has not been imported (see Art/README.md).
	 */
	void Dress(ACharacter& Character, TSubclassOf<UAnimInstance> AnimClass, UWeaponComponent& Weapon, UStaticMeshComponent& Placeholder);

	/** Paints the armour. Glow is the strength of the lights on it. */
	void Paint(ACharacter& Character, const FLinearColor& Color, float Glow);

	/** Flinches from a bullet that flew this way and did not kill. */
	void TakeHit(ACharacter& Character, const FVector& Along, bool bHard);

	/** Falls away from the killer and goes limp, whatever it was that killed. Call it while the character can still move. */
	void Fall(ACharacter& Character, const AController* Killer);

	/** Acts out a clip for a film. StopScene gives the body back to the game. */
	void PlayScene(ACharacter& Character, const TCHAR* Name, bool bLoop = false, float FadeSeconds = 0.0f, double StartTime = 0.0);
	void StopScene(ACharacter& Character);
}
