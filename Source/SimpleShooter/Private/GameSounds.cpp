#include "GameSounds.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	struct FSoundPlan
	{
		const TCHAR* Name;
		int32 Takes;  // 1 is S_Name, more are S_Name_1, S_Name_2 and so on
		float Volume;
		float Reach;  // cm until it is silent. 0 is the same everywhere
	};

	constexpr FSoundPlan Plans[] = {
		{ TEXT("Shot"), 4, 0.85f, 12000.0f },
		{ TEXT("Reload"), 1, 0.8f, 1800.0f },
		{ TEXT("Dry"), 1, 0.7f, 1200.0f },
		{ TEXT("Casing"), 3, 0.5f, 1100.0f },
		{ TEXT("HitGround"), 3, 0.7f, 5000.0f },
		{ TEXT("HitMetal"), 3, 0.7f, 6000.0f },
		{ TEXT("HitBody"), 3, 0.9f, 4500.0f },
		{ TEXT("Step"), 6, 0.55f, 2200.0f },
		{ TEXT("Hurt"), 4, 0.8f, 3000.0f },
		{ TEXT("Death"), 3, 0.8f, 3500.0f },
		{ TEXT("Fall"), 1, 0.8f, 3000.0f },
		{ TEXT("Land"), 1, 1.0f, 5000.0f },
		{ TEXT("Wave"), 1, 0.7f, 0.0f },
		{ TEXT("Dropship"), 1, 0.9f, 0.0f },
		{ TEXT("Win"), 1, 0.9f, 0.0f },
		{ TEXT("Lose"), 1, 0.9f, 0.0f },
		{ TEXT("Ambience"), 1, 0.8f, 0.0f },
		{ TEXT("Music"), 1, 0.5f, 0.0f },
	};

	UGameSounds* SoundsOf(const UObject* World)
	{
		return World && World->GetWorld() ? World->GetWorld()->GetSubsystem<UGameSounds>() : nullptr;
	}
}

void UGameSounds::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);

	for (const FSoundPlan& Plan : Plans)
	{
		FSoundSet Set;
		Set.Volume = Plan.Volume;
		Set.Distance = Plan.Reach > 0.0f ? MakeDistance(FMath::Min(Plan.Reach * 0.08f, 500.0f), Plan.Reach) : nullptr;
		for (int32 Take = 1; Take <= Plan.Takes; ++Take)
		{
			const FString File = Plan.Takes == 1 ? FString::Printf(TEXT("S_%s"), Plan.Name) : FString::Printf(TEXT("S_%s_%d"), Plan.Name, Take);
			if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sounds/%s.%s"), *File, *File), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Set.Takes.Add(Sound);
			}
		}
		if (!Set.Takes.IsEmpty())
		{
			Sets.Add(Plan.Name, MoveTemp(Set));
		}
	}
}

USoundAttenuation* UGameSounds::MakeDistance(float Near, float Reach)
{
	USoundAttenuation* Made = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& Settings = Made->Attenuation;
	Settings.AttenuationShapeExtents = FVector(Near, 0.0, 0.0); // full volume up to here
	Settings.FalloffDistance = Reach;
	Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	Settings.dBAttenuationAtMax = -50.0f;
	// Air swallows the high notes first, so a far shot is a thud.
	Settings.bAttenuateWithLPF = true;
	Settings.LPFRadiusMin = Near * 2.0f;
	Settings.LPFRadiusMax = Reach;
	Settings.LPFFrequencyAtMin = 20000.0f;
	Settings.LPFFrequencyAtMax = 1400.0f;
	return Made;
}

USoundBase* UGameSounds::Pick(FSoundSet& Set) const
{
	int32 Take = FMath::RandHelper(Set.Takes.Num());
	if (Take == Set.Last)
	{
		Take = (Take + 1) % Set.Takes.Num();
	}
	Set.Last = Take;
	return Set.Takes[Take];
}

void GameSounds::Play(const UObject* World, FName Name, float Volume)
{
	UGameSounds* Sounds = SoundsOf(World);
	if (FSoundSet* Set = Sounds ? Sounds->Find(Name) : nullptr)
	{
		UGameplayStatics::PlaySound2D(World, Sounds->Pick(*Set), Set->Volume * Volume);
	}
}

void GameSounds::PlayAt(const UObject* World, FName Name, const FVector& At, float Volume)
{
	UGameSounds* Sounds = SoundsOf(World);
	if (FSoundSet* Set = Sounds ? Sounds->Find(Name) : nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(World, Sounds->Pick(*Set), At, Set->Volume * Volume, FMath::FRandRange(0.96f, 1.04f), 0.0f, Set->Distance);
	}
}

void GameSounds::Loop(const UObject* World, FName Name)
{
	UGameSounds* Sounds = SoundsOf(World);
	if (FSoundSet* Set = Sounds ? Sounds->Find(Name) : nullptr)
	{
		UGameplayStatics::SpawnSound2D(World, Sounds->Pick(*Set), Set->Volume);
	}
}
