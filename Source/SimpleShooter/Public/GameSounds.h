#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameSounds.generated.h"

class USoundAttenuation;
class USoundBase;

/** The recordings of one kind of sound, such as four different rifle shots. */
USTRUCT()
struct FSoundSet
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> Takes;

	/** How it fades with distance. Null for music and other sounds without a place. */
	UPROPERTY()
	TObjectPtr<USoundAttenuation> Distance;

	float Volume = 1.0f;
	int32 Last = INDEX_NONE;
};

/** Holds every sound of the game, so that none has to be read from disk in the middle of a fight. */
UCLASS()
class SIMPLESHOOTER_API UGameSounds : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;

	/** One of the recordings with this name, never the same one twice in a row. */
	USoundBase* Pick(FSoundSet& Set) const;

	FSoundSet* Find(FName Name) { return Sets.Find(Name); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

private:
	USoundAttenuation* MakeDistance(float Near, float Reach);

	UPROPERTY()
	TMap<FName, FSoundSet> Sets;
};

/** Plays sounds by name. Silent if they have not been imported yet. */
namespace GameSounds
{
	void Play(const UObject* World, FName Name, float Volume = 1.0f);

	/** Heard from where it happens: duller with distance, and never quite the same pitch twice. */
	void PlayAt(const UObject* World, FName Name, const FVector& At, float Volume = 1.0f);

	/** Keeps going until the level closes. The sound itself has to be set to loop. */
	void Loop(const UObject* World, FName Name);
}
