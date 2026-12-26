#pragma once

#include "CoreMinimal.h"

class USoundBase;

/** Plays the sounds in /Game/Sounds by name. Silent if they have not been imported yet. */
namespace GameSounds
{
	/** Everything, so that nothing has to be read from disk in the middle of a fight. */
	TArray<TObjectPtr<USoundBase>> LoadAll();

	void Play(const UObject* World, const TCHAR* Name, float Volume = 1.0f);

	/** Quieter with distance, and never quite the same pitch twice. */
	void PlayAt(const UObject* World, const TCHAR* Name, const FVector& At, float Volume = 1.0f);

	/** Keeps going until the level closes. The sound itself has to be set to loop. */
	void Loop(const UObject* World, const TCHAR* Name, float Volume = 1.0f);
}
