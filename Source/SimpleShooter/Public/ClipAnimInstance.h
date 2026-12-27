#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ShooterRules.h"
#include "ClipAnimInstance.generated.h"

class UAnimSequence;

/** One clip that is playing or fading out. */
struct FPlayingClip
{
	const UAnimSequence* Clip = nullptr;
	double Time = 0.0;
	float Rate = 1.0f;
	bool bLoop = true;
	bool bTravels = false; // the clip may move the body away from the character, such as a fall
	float Weight = 1.0f;   // how much it covers the clips before it
	float FadeSeconds = 0.0f;
};

/** A stack of clips where the newest fades in over the older ones. */
struct FClipTrack
{
	TArray<FPlayingClip, TInlineAllocator<4>> Clips;

	void Play(const UAnimSequence* Clip, float Rate, bool bLoop, float FadeSeconds, bool bRestart, double StartTime = 0.0, bool bTravels = false);
	void Advance(float DeltaSeconds);
	const UAnimSequence* GetCurrent() const { return Clips.IsEmpty() ? nullptr : Clips.Last().Clip; }
	bool IsOver() const { return !Clips.IsEmpty() && !Clips.Last().bLoop && Clips.Last().Time >= Clips.Last().Clip->GetPlayLength(); }
};

/** Where the feet are in a walk or run clip. Found by looking at the clip, so no numbers have to be typed in. */
struct FStrideShape
{
	double Steps = 1.0;  // pairs of steps in the clip
	double Offset = 0.0; // where in a pair the clip begins. The left foot is highest at 0
};

/** One part of the mix of walk and run clips. */
struct FStrideClip
{
	const UAnimSequence* Clip = nullptr;
	FStrideShape Shape;
	float Weight = 0.0f;
};

/** What the pose is built from. Written on the game thread and read on the animation thread. */
struct FClipAnimState
{
	FClipTrack Body;
	TArray<FStrideClip, TInlineAllocator<8>> Strides; // walking and running, all at the same point of the step
	double Step = 0.0;
	float StrideWeight = 0.0f;
	FClipTrack Upper;       // replaces the pose from the spine up
	float UpperWeight = 0.0f;
	FClipTrack Recoil;      // these two are added on top of whatever is playing
	FClipTrack Flinch;
	float AimPitch = 0.0f;  // degrees, bends the spine up or down
	float LegYaw = 0.0f;    // degrees the hips are turned away from where the chest looks
	ShooterRules::Stance Stance;
	FTransform Grip = FTransform::Identity; // the left hand, seen from the right hand
	float GripWeight = 0.0f;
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
	void EvaluateStrides(FPoseContext& Output);
	void AddOnTop(const FClipTrack& Track, FPoseContext& Output);
	void TurnBody(FCompactPose& Pose, const FCompactPose* Upper) const;
	void HoldStance(FCompactPose& Pose) const;
	void HoldGrip(FCompactPose& Pose) const;
};

/**
 * Plays and blends the mannequin's animation clips from C++ instead of an Animation Blueprint, so the logic can be read as text.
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

	/** A clip in the mannequin's folder, such as "Rifle/MM_Rifle_Fire". */
	static UAnimSequence* LoadClip(const TCHAR* Name);

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FClipAnimProxy(this); }

	/** Called every frame on the game thread. */
	virtual void ChooseClips(float DeltaSeconds) {}

	/** Called when a foot comes down while walking or running. */
	virtual void OnFootDown(bool bLeft) {}

	/** The whole body. Playing the clip that is already on changes its speed only. */
	void PlayBody(const UAnimSequence* Clip, float Rate = 1.0f, bool bLoop = true, float FadeSeconds = 0.15f, bool bRestart = false, bool bTravels = false);

	/** Mixes the walk and run clips for a velocity. Eight clips each: forward, then clockwise in steps of 45 degrees. */
	void PlayStrides(TConstArrayView<TObjectPtr<UAnimSequence>> Walk, float WalkClipSpeed, TConstArrayView<TObjectPtr<UAnimSequence>> Run, float RunClipSpeed, double AngleDegrees, float Speed, float DeltaSeconds);

	/** Shuffles the feet on the spot, while the hips turn after the chest. */
	void PlayTurn(const UAnimSequence* Clip, float Weight, float StepsPerSecond, float DeltaSeconds);
	void StopStrides(float DeltaSeconds);

	/** Only the spine, arms and head, over whatever the legs are doing. Null fades it out. */
	void PlayUpper(const UAnimSequence* Clip, float Rate = 1.0f, bool bLoop = true, float FadeSeconds = 0.08f, bool bRestart = false);

	/** For additive clips, which are played on top of everything else. */
	void PlayRecoil(const UAnimSequence* Clip) { State.Recoil.Play(Clip, 1.0f, false, 0.035f, true); }
	void PlayFlinch(const UAnimSequence* Clip) { State.Flinch.Play(Clip, 1.0f, false, 0.05f, true); }

	void SetAimPitch(float Degrees) { State.AimPitch = Degrees; }
	void SetLegYaw(float Degrees) { State.LegYaw = Degrees; }

	/** Crouches, ducks and leans with whatever clip is playing. The feet stay where the clip has them. */
	void SetStance(const ShooterRules::Stance& Stance) { State.Stance = Stance; }

	/** Learns from the first frame of a clip how the left hand lies on the rifle. */
	void LearnGrip(const UAnimSequence* Clip);
	void SetGripWeight(float Weight) { State.GripWeight = Weight; }

	bool IsBodyOver() const { return State.Body.IsOver(); }
	double GetUpperTime() const { return State.Upper.Clips.IsEmpty() ? 0.0 : State.Upper.Clips.Last().Time; }

private:
	/** The pose of a clip in the model's own space. Bones that are not found stay at the origin. */
	TArray<FTransform> LookAt(const UAnimSequence& Clip, double Time, TConstArrayView<FName> BoneNames);
	FStrideShape FindShape(const UAnimSequence& Clip);
	void WalkOn(double Steps);

	/** Kept here so that they stay loaded while they fade out. */
	UPROPERTY()
	TArray<TObjectPtr<const UAnimSequence>> SceneClips;

	TMap<const UAnimSequence*, float> StrideWeights; // these follow the wanted mix with a little delay
	FClipAnimState State;
	bool bUpperWanted = false;
	bool bInScene = false;
};
