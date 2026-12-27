#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Dropship.generated.h"

class UPointLightComponent;
class USpotLightComponent;
class UStaticMeshComponent;

/** The ship in the films. It flies in, hovers over a place, and leaves again if it is told to. */
UCLASS(NotPlaceable, Transient)
class SIMPLESHOOTER_API ADropship : public AActor
{
	GENERATED_BODY()

public:
	ADropship();

	/** HoverSeconds of 0 means that it stays. */
	static ADropship* Spawn(UWorld& World, const FVector& From, const FVector& Hover, const FVector& To, float HoverSeconds);

	/** Lets a rope down to the ground, through this place. It leaves with the ship. */
	void DropRope(const FVector& Through);

	virtual void Tick(float DeltaSeconds) override;

	static constexpr float ArriveSeconds = 3.0f;
	static constexpr float LeaveSeconds = 3.0f;

private:
	FVector PlaceAt(float Seconds) const;
	void BlowDust();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hull;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Rope;

	UPROPERTY()
	TObjectPtr<USpotLightComponent> Beam;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Engines;

	FVector Start = FVector::ZeroVector;
	FVector Middle = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	float Wait = 0.0f;
	float Age = 0.0f;
	float NextDust = 0.0f;
	double Heading = 0.0;
};
