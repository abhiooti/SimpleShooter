#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShotEffect.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/** The look of one shot: a muzzle flash, a tracer that flies to the hit, and a spark there. The damage is already done. */
UCLASS(NotPlaceable, Transient)
class SIMPLESHOOTER_API AShotEffect : public AActor
{
	GENERATED_BODY()

public:
	AShotEffect();

	static void Spawn(UWorld& World, const FVector& Muzzle, const FVector& End, bool bHitSomething);

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tracer;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spark;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Flash;

	FVector Start = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	double Distance = 0.0;
	double Travelled = 0.0;
	float Age = 0.0f;
	float SparkAge = 0.0f;
	bool bSparkAtEnd = false;
};
