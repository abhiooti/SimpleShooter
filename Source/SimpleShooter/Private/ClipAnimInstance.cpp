#include "ClipAnimInstance.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
	const FName SpineBone(TEXT("spine"));
	constexpr float UpperFadeSeconds = 0.12f;

	void BlendPose(FCompactPose& Pose, const FCompactPose& Over, float Weight)
	{
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
		{
			Pose[Bone].BlendWith(Over[Bone], Weight);
		}
	}
}

void FClipTrack::Play(const UAnimSequence* Clip, float Rate, bool bLoop, float FadeSeconds, bool bRestart, double StartTime)
{
	if (!Clip)
	{
		return;
	}
	if (GetCurrent() == Clip && !bRestart)
	{
		Clips.Last().Rate = Rate;
		return;
	}

	FPlayingClip New;
	New.Clip = Clip;
	New.Rate = Rate;
	New.bLoop = bLoop;
	New.Time = StartTime;
	New.FadeSeconds = FadeSeconds;
	New.Weight = Clips.IsEmpty() || FadeSeconds <= 0.0f ? 1.0f : 0.0f;
	if (bLoop && !Clips.IsEmpty() && Clips.Last().bLoop)
	{
		// Keep the same point in the step, so turning from a run into a sidestep does not trip over the feet.
		New.Time = Clips.Last().Time / Clips.Last().Clip->GetPlayLength() * Clip->GetPlayLength();
	}
	if (Clips.Num() == 4)
	{
		Clips.RemoveAt(0);
	}
	Clips.Add(New);
}

void FClipTrack::Advance(float DeltaSeconds)
{
	int32 Covered = 0; // everything under a clip at full weight is invisible
	for (int32 Index = 0; Index < Clips.Num(); ++Index)
	{
		FPlayingClip& Playing = Clips[Index];
		const double Length = Playing.Clip->GetPlayLength();
		Playing.Time += DeltaSeconds * Playing.Rate;
		Playing.Time = Playing.bLoop ? FMath::Fmod(Playing.Time, Length) : FMath::Min(Playing.Time, Length);
		if (Playing.Weight < 1.0f)
		{
			Playing.Weight = FMath::Min(Playing.Weight + DeltaSeconds / Playing.FadeSeconds, 1.0f);
		}
		if (Playing.Weight >= 1.0f)
		{
			Covered = Index;
		}
	}
	Clips.RemoveAt(0, Covered);
}

void UClipAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	bUpperWanted = false;
	if (!bInScene)
	{
		ChooseClips(DeltaSeconds);
	}

	State.Body.Advance(DeltaSeconds);
	State.Upper.Advance(DeltaSeconds);
	State.UpperWeight = FMath::FInterpConstantTo(State.UpperWeight, bUpperWanted ? 1.0f : 0.0f, DeltaSeconds, 1.0f / UpperFadeSeconds);
	if (State.UpperWeight <= 0.0f)
	{
		State.Upper.Clips.Reset();
	}

	GetProxyOnGameThread<FClipAnimProxy>().State = State;
}

void UClipAnimInstance::PlayScene(const TCHAR* Name, bool bLoop, float FadeSeconds, double StartTime)
{
	const UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Animations/A_%s.A_%s"), Name, Name));
	if (!Clip)
	{
		return; // the art has not been imported yet
	}
	SceneClips.AddUnique(Clip);
	SetAimPitch(0.0f);
	State.Body.Play(Clip, 1.0f, bLoop, FadeSeconds, true, StartTime);
	bInScene = true;
	// Some clips leave the ground, and what is outside the bounds may not be drawn.
	GetSkelMeshComponent()->SetBoundsScale(8.0f);
	// Pose now, or a cut to this character would show its old pose for one frame.
	GetSkelMeshComponent()->TickAnimation(0.0f, false);
	GetSkelMeshComponent()->RefreshBoneTransforms();
}

void UClipAnimInstance::StopScene()
{
	if (bInScene)
	{
		bInScene = false;
		GetSkelMeshComponent()->SetBoundsScale(1.0f);
	}
}

void UClipAnimInstance::PlayBody(const UAnimSequence* Clip, float Rate, bool bLoop, float FadeSeconds, bool bRestart)
{
	State.Body.Play(Clip, Rate, bLoop, FadeSeconds, bRestart);
}

void UClipAnimInstance::PlayUpper(const UAnimSequence* Clip, float Rate, bool bLoop, float FadeSeconds, bool bRestart)
{
	bUpperWanted = Clip != nullptr;
	State.Upper.Play(Clip, Rate, bLoop, FadeSeconds, bRestart);
}

int32 UClipAnimInstance::DirectionIndex(const FVector& Velocity, const FRotator& Facing)
{
	const FVector Local = FRotator(0.0, Facing.Yaw, 0.0).UnrotateVector(Velocity);
	if (FMath::Abs(Local.X) >= FMath::Abs(Local.Y) * 0.8) // diagonals look better as a forward run
	{
		return Local.X >= 0.0 ? 0 : 1;
	}
	return Local.Y < 0.0 ? 2 : 3;
}

void FClipAnimProxy::EvaluateTrack(const FClipTrack& Track, FPoseContext& Output)
{
	Output.ResetToRefPose();
	for (int32 Index = 0; Index < Track.Clips.Num(); ++Index)
	{
		const FPlayingClip& Playing = Track.Clips[Index];
		const FAnimExtractContext Extract(Playing.Time, false, FDeltaTimeRecord(), Playing.bLoop);
		if (Index == 0)
		{
			FAnimationPoseData Data(Output);
			Playing.Clip->GetAnimationPose(Data, Extract);
			continue;
		}
		FPoseContext Over(this);
		FAnimationPoseData Data(Over);
		Playing.Clip->GetAnimationPose(Data, Extract);
		BlendPose(Output.Pose, Over.Pose, Playing.Weight);
	}
}

bool FClipAnimProxy::Evaluate(FPoseContext& Output)
{
	if (State.Body.Clips.IsEmpty())
	{
		Output.ResetToRefPose();
		return true;
	}
	EvaluateTrack(State.Body, Output);

	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& RefSkeleton = Bones.GetReferenceSkeleton();
	const bool bUseUpper = State.UpperWeight > 0.0f && !State.Upper.Clips.IsEmpty();
	FPoseContext Upper(this);
	if (bUseUpper)
	{
		EvaluateTrack(State.Upper, Upper);
	}

	// Parents always come before their children, so one pass finds every bone from the spine up.
	TArray<bool, TInlineAllocator<64>> IsUpper;
	IsUpper.SetNumZeroed(Output.Pose.GetNumBones());
	for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
	{
		const FCompactPoseBoneIndex Parent = Output.Pose.GetParentBoneIndex(Bone);
		const bool bIsSpine = RefSkeleton.GetBoneName(Bones.MakeMeshPoseIndex(Bone).GetInt()) == SpineBone;
		IsUpper[Bone.GetInt()] = bIsSpine || (Parent.IsValid() && IsUpper[Parent.GetInt()]);

		if (bUseUpper && IsUpper[Bone.GetInt()])
		{
			Output.Pose[Bone].BlendWith(Upper.Pose[Bone], State.UpperWeight);
		}
		if (bIsSpine && !FMath::IsNearlyZero(State.AimPitch))
		{
			// The mesh faces +Y, so looking up is a turn around X. Bone rotations are relative to the parent.
			FQuat ParentTurn = FQuat::Identity;
			for (FCompactPoseBoneIndex Up = Parent; Up.IsValid(); Up = Output.Pose.GetParentBoneIndex(Up))
			{
				ParentTurn = Output.Pose[Up].GetRotation() * ParentTurn;
			}
			const FQuat Pitch(FVector::XAxisVector, FMath::DegreesToRadians(State.AimPitch));
			Output.Pose[Bone].SetRotation((ParentTurn.Inverse() * Pitch * ParentTurn * Output.Pose[Bone].GetRotation()).GetNormalized());
		}
	}
	return true;
}
