#include "GameSounds.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr double SilentDistance = 5000.0;

	USoundBase* Find(const TCHAR* Name)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sounds/S_%s.S_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

TArray<TObjectPtr<USoundBase>> GameSounds::LoadAll()
{
	TArray<TObjectPtr<USoundBase>> Loaded;
	for (const TCHAR* Name : { TEXT("Shot_1"), TEXT("Shot_2"), TEXT("Shot_3"), TEXT("Impact"), TEXT("Reload"), TEXT("RobotDown"), TEXT("Wave"),
		TEXT("Win"), TEXT("Lose"), TEXT("Dropship"), TEXT("Land"), TEXT("PowerUp"), TEXT("Music") })
	{
		Loaded.Add(Find(Name));
	}
	return Loaded;
}

void GameSounds::Play(const UObject* World, const TCHAR* Name, float Volume)
{
	UGameplayStatics::PlaySound2D(World, Find(Name), Volume);
}

void GameSounds::PlayAt(const UObject* World, const TCHAR* Name, const FVector& At, float Volume)
{
	const APlayerCameraManager* Listener = UGameplayStatics::GetPlayerCameraManager(World, 0);
	const double Near = Listener ? FMath::Max(1.0 - FVector::Dist(Listener->GetCameraLocation(), At) / SilentDistance, 0.0) : 1.0;
	UGameplayStatics::PlaySoundAtLocation(World, Find(Name), At, static_cast<float>(Volume * Near * Near), FMath::FRandRange(0.95f, 1.05f));
}

void GameSounds::Loop(const UObject* World, const TCHAR* Name, float Volume)
{
	UGameplayStatics::SpawnSound2D(World, Find(Name), Volume);
}
