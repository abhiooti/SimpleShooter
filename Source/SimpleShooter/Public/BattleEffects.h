#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleEffects.generated.h"

class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class USpriteLayerComponent;
struct FHitResult;
struct FSprite;

/** A used cartridge on its way to the ground. */
struct FCasing
{
	FVector At = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	FRotator Turn = FRotator::ZeroRotator;
	FRotator Spin = FRotator::ZeroRotator;
	double Floor = 0.0;
	float Age = 0.0f;
	int32 Bounces = 0;
};

/**
 * Everything you see when guns go off: flashes, smoke, tracers, cartridges, sparks, dust, blood and the marks they leave.
 * There is one in the level. It keeps its parts and uses them again, so nothing is created in the middle of a fight.
 */
UCLASS(NotPlaceable, Transient)
class SIMPLESHOOTER_API ABattleEffects : public AActor
{
	GENERATED_BODY()

public:
	ABattleEffects();

	/** The one in this level. Null in the editor and before the match. */
	static ABattleEffects* Get(const UObject* World);

	/** The flash and smoke at the end of a barrel. */
	void ShowShot(const FVector& Muzzle, const FVector& Along);

	/** A cartridge thrown out of the side of the gun. */
	void ThrowCasing(const FVector& From, const FVector& Out, const FVector& GunVelocity);

	void ShowTracer(const FVector& From, const FVector& To);

	/** What the bullet does to the thing it hits: concrete, steel or a body. */
	void ShowHit(const FHitResult& Hit, const FVector& Along);

	/** Dust under a boot. Strength is 1 for a run. */
	void ShowStep(const FVector& Foot, float Strength);

	/** Dust rolling away from something heavy that came down, or from a ship's engines. */
	void ShowDustRing(const FVector& Ground, double Radius, int32 Count, double Speed);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void HitBody(const FHitResult& Hit, const FVector& Along);
	void HitSteel(const FHitResult& Hit, const FVector& Along);
	void HitStone(const FHitResult& Hit);
	UDecalComponent* MakeMark();
	void AddMark(UMaterialInterface* Look, const FVector& At, const FVector& Normal, double Size);
	void Flash(const FVector& At, float Intensity, float Radius);
	void UpdateCasings(float DeltaSeconds);

	UPROPERTY()
	TObjectPtr<USpriteLayerComponent> Flashes;

	UPROPERTY()
	TObjectPtr<USpriteLayerComponent> Smoke;

	UPROPERTY()
	TObjectPtr<USpriteLayerComponent> Dust;

	UPROPERTY()
	TObjectPtr<USpriteLayerComponent> Sparks;

	UPROPERTY()
	TObjectPtr<USpriteLayerComponent> Chips;

	UPROPERTY()
	TObjectPtr<USpriteLayerComponent> BloodSpray;

	UPROPERTY()
	TObjectPtr<USpriteLayerComponent> BloodMist;

	UPROPERTY()
	TObjectPtr<USpriteLayerComponent> BloodDrops;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> CasingMesh;

	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Lights;

	/** The oldest one goes when there are too many. */
	UPROPERTY()
	TArray<TObjectPtr<UDecalComponent>> Marks;

	/** See BeginPlay. */
	UPROPERTY()
	TObjectPtr<UDecalComponent> Unseen;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> HoleLook;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SplatLook;

	TArray<FCasing> Casings;
	int32 NextCasing = 0;
	int32 NextLight = 0;
	int32 NextMark = 0;
};
