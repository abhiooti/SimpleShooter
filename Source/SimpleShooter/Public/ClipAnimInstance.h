#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ClipAnimInstance.generated.h"

class UAnimSequence;

/** One clip that is playing or fading out. */
struct FPlayingClip
{
	const UAnimSequence* Clip = nullptr;
	double Time = 0.0;
	float Rate = 1.0f;
	bool bLoop = true;
	float Weight = 1.0f; // how much it covers the clips before it
	float FadeSeconds = 0.0f;
};

/** A stack of clips where the newest fades in over the older ones. */
struct FClipTrack
{
	TArray<FPlayingClip, TInlineAllocator<4>> Clips;

	void Play(const UAnimSequence* Clip, float Rate, bool bLoop, float FadeSeconds, bool bRestart, double StartTime = 0.0);
	void Advance(float DeltaSeconds);
	const UAnimSequence* GetCurrent() const { return Clips.IsEmpty() ? nullptr : Clips.Last().Clip; }
};

/** What the pose is built from. Written on the game thread and read on the animation thread. */
struct FClipAnimState
{
	FClipTrack Body;
	FClipTrack Upper;       // replaces the pose from the spine up
	float UpperWeight = 0.0f;
	float AimPitch = 0.0f;  // degrees, bends the spine up or down
};

/** Builds the pose. Unreal may run Evaluate on a worker thread, so it only uses its own copy of the state. */
struct FClipAnimProxy : public FAnimInstanceProxy
{
	FClipAnimProxy() = default;
	explicit FClipAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual bool Evaluate(FPoseContext& Output) override;

	FClipAnimState State;

private:
	void EvaluateTrack(const FClipTrack& Track, FPoseContext& Output);
};

/**
 * Plays and blends animation clips from C++ instead of an Animation Blueprint, so the logic can be read as text.
 * A child class chooses the clips in ChooseClips.
 */
UCLASS(Abstract, Transient)
class SIMPLESHOOTER_API UClipAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Acts out a clip for a film, whatever the character is doing, until StopScene. The last pose is held unless it loops. */
	void PlayScene(const TCHAR* Name, bool bLoop = false, float FadeSeconds = 0.0f, double StartTime = 0.0);
	void StopScene();
	bool IsInScene() const { return bInScene; }

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FClipAnimProxy(this); }

	/** Called every frame on the game thread. */
	virtual void ChooseClips(float DeltaSeconds) {}

	/** The whole body. Playing the clip that is already on changes its speed only. */
	void PlayBody(const UAnimSequence* Clip, float Rate = 1.0f, bool bLoop = true, float FadeSeconds = 0.15f, bool bRestart = false);

	/** Only the spine, arms and head, over whatever the legs are doing. Null fades it out. */
	void PlayUpper(const UAnimSequence* Clip, float Rate = 1.0f, bool bLoop = true, float FadeSeconds = 0.08f, bool bRestart = false);

	void SetAimPitch(float Degrees) { State.AimPitch = Degrees; }

	/** Picks one of four movement clips from the direction of travel, relative to where the character faces. */
	static int32 DirectionIndex(const FVector& Velocity, const FRotator& Facing); // 0 forward, 1 back, 2 left, 3 right

private:
	/** Kept here so that they stay loaded while they fade out. */
	UPROPERTY()
	TArray<TObjectPtr<const UAnimSequence>> SceneClips;

	FClipAnimState State;
	bool bUpperWanted = false;
	bool bInScene = false;
};
