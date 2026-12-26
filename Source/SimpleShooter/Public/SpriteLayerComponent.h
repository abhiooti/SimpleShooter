#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SpriteLayerComponent.generated.h"

enum class ESpriteFacing : uint8
{
	Camera,  // a puff of smoke
	Upright, // a flame: turns to the camera around the world's up axis only
	Flight,  // a spark: long in the direction it flies
	Fixed    // lies on a surface, and Axis is the way it faces
};

/** One flat picture that flies through the level: a puff of smoke, a spark or a spray of blood. */
struct FSprite
{
	FVector At = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	FVector Axis = FVector::UpVector;     // the way the top of the picture points, for a burst out of a wall
	double Gravity = 0.0;                 // cm/s². Negative rises
	double Drag = 0.0;                    // how quickly the speed is lost
	double Bounce = -1.0;                 // speed kept when it hits the ground. Below 0 it falls through
	double Floor = 0.0;                   // height of that ground
	FVector2D Size = FVector2D(20.0);     // cm, when it appears
	FVector2D EndSize = FVector2D(20.0);
	float Stretch = 0.0f;                 // only for Flight: seconds of flight that the streak is long
	float Roll = 0.0f;                    // degrees
	float RollSpeed = 0.0f;
	float Life = 1.0f;
	float Delay = 0.0f;                   // seconds before it appears
	float FadeIn = 0.0f;                  // parts of its life
	float FadeOut = 0.5f;
	float FirstFrame = 0.0f;              // of the film strip
	float LastFrame = 0.0f;
	FLinearColor Color = FLinearColor::White; // alpha is how solid it is
	float Glow = 1.0f;                    // brightness of the parts that give off light
	bool bMirror = false;
	float Age = 0.0f;
};

/**
 * Draws all sprites that share a material, as one mesh that is rebuilt every frame.
 * The pictures are film strips: a texture with the frames of a simulated fire or cloud side by side.
 */
UCLASS()
class SIMPLESHOOTER_API USpriteLayerComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	explicit USpriteLayerComponent(const FObjectInitializer& ObjectInitializer);

	/** Columns is the number of frames in a row of the texture, and the texture is square. */
	void SetUp(const TCHAR* MaterialName, int32 NewColumns, ESpriteFacing NewFacing, int32 NewLimit = 300);

	/** Makes room by dropping the oldest when there are too many. */
	void Add(const FSprite& Sprite);

	int32 GetFrameCount() const { return Columns * Columns; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Move(FSprite& Sprite, float DeltaTime) const;
	void Rebuild();

	/** Towards the sun, so that smoke is bright on the right side. */
	FVector FindSun() const;

	TArray<FSprite> Sprites;
	ESpriteFacing Facing = ESpriteFacing::Camera;
	int32 Columns = 1;
	int32 Limit = 300;
	FVector SunDirection = FVector::ZeroVector;
	bool bDrawn = false;
};
