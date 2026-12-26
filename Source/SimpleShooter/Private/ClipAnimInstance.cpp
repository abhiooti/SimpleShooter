#include "ClipAnimInstance.h"
#include "AnimationRuntime.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/Paths.h"
#include "TwoBoneIK.h"

namespace
{
	const FName SpineBone(TEXT("spine_01"));
	const FName LeftHand(TEXT("hand_l"));
	const FName RightHand(TEXT("hand_r"));
	constexpr float UpperFadeSeconds = 0.1f;
	constexpr float StrideFadeSpeed = 9.0f;
	constexpr int32 LooksPerClip = 40;

	// Aiming up or down is shared out along the back, so that it bends instead of breaking at the waist.
	struct FSpinePart
	{
		FName Bone;
		double Share;
	};
	const FSpinePart SpineParts[] = { { TEXT("spine_02"), 0.25 }, { TEXT("spine_03"), 0.35 }, { TEXT("spine_05"), 0.4 } };

	void BlendPose(FCompactPose& Pose, const FCompactPose& Over, float Weight)
	{
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
		{
			Pose[Bone].BlendWith(Over[Bone], Weight);
		}
	}

	FCompactPoseBoneIndex FindBone(const FCompactPose& Pose, FName Name)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetReferenceSkeleton().FindBoneIndex(Name)));
	}

	/** A bone in the model's own space instead of its parent's. */
	FTransform InModel(const FCompactPose& Pose, FCompactPoseBoneIndex Bone)
	{
		FTransform Place = FTransform::Identity;
		for (; Bone.IsValid(); Bone = Pose.GetParentBoneIndex(Bone))
		{
			Place = Place * Pose[Bone];
		}
		return Place;
	}

	/** Turns a bone, and everything that hangs on it, around an axis of the model. */
	void TurnBone(FCompactPose& Pose, FName Name, const FQuat& Turn)
	{
		const FCompactPoseBoneIndex Bone = FindBone(Pose, Name);
		if (Bone.IsValid())
		{
			const FQuat Parent = InModel(Pose, Pose.GetParentBoneIndex(Bone)).GetRotation();
			Pose[Bone].SetRotation((Parent.Inverse() * Turn * Parent * Pose[Bone].GetRotation()).GetNormalized());
		}
	}

	/** Most clips carry the character along. The movement component does that here, so the root stays put. */
	void HoldRoot(FCompactPose& Pose)
	{
		const FCompactPoseBoneIndex Root(0);
		Pose[Root] = Pose.GetBoneContainer().GetRefPoseTransform(Root);
	}
}

void FClipTrack::Play(const UAnimSequence* Clip, float Rate, bool bLoop, float FadeSeconds, bool bRestart, double StartTime, bool bTravels)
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
	New.bTravels = bTravels;
	New.Time = StartTime;
	New.FadeSeconds = FadeSeconds;
	New.Weight = Clips.IsEmpty() || FadeSeconds <= 0.0f ? 1.0f : 0.0f;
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

// ---------------------------------------------------------------- choosing, on the game thread

UAnimSequence* UClipAnimInstance::LoadClip(const TCHAR* Name)
{
	return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/%s.%s"), Name, *FPaths::GetBaseFilename(Name)), nullptr, LOAD_NoWarn | LOAD_Quiet);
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
	for (FClipTrack* Track : { &State.Recoil, &State.Flinch })
	{
		Track->Advance(DeltaSeconds);
		if (Track->IsOver())
		{
			Track->Clips.Reset();
		}
	}
	State.UpperWeight = FMath::FInterpConstantTo(State.UpperWeight, bUpperWanted ? 1.0f : 0.0f, DeltaSeconds, 1.0f / UpperFadeSeconds);
	if (State.UpperWeight <= 0.0f)
	{
		State.Upper.Clips.Reset();
	}

	GetProxyOnGameThread<FClipAnimProxy>().State = State;
}

void UClipAnimInstance::PlayScene(const TCHAR* Name, bool bLoop, float FadeSeconds, double StartTime)
{
	const UAnimSequence* Clip = LoadClip(Name);
	if (!Clip)
	{
		return; // the art has not been imported yet
	}
	SceneClips.AddUnique(Clip);
	State.Body.Play(Clip, 1.0f, bLoop, FadeSeconds, true, StartTime);
	State.StrideWeight = 0.0f;
	State.UpperWeight = 0.0f;
	State.GripWeight = 0.0f; // the clip moves both hands
	State.AimPitch = 0.0f;
	State.LegYaw = 0.0f;
	bInScene = true;
	// Pose now, or a cut to this character would show its old pose for one frame.
	GetSkelMeshComponent()->TickAnimation(0.0f, false);
	GetSkelMeshComponent()->RefreshBoneTransforms();
}

void UClipAnimInstance::StopScene()
{
	bInScene = false;
}

void UClipAnimInstance::PlayBody(const UAnimSequence* Clip, float Rate, bool bLoop, float FadeSeconds, bool bRestart, bool bTravels)
{
	State.Body.Play(Clip, Rate, bLoop, FadeSeconds, bRestart, 0.0, bTravels);
}

void UClipAnimInstance::PlayUpper(const UAnimSequence* Clip, float Rate, bool bLoop, float FadeSeconds, bool bRestart)
{
	bUpperWanted = Clip != nullptr;
	State.Upper.Play(Clip, Rate, bLoop, FadeSeconds, bRestart);
}

TArray<FTransform> UClipAnimInstance::LookAt(const UAnimSequence& Clip, double Time, TConstArrayView<FName> BoneNames)
{
	const FMemMark Mark(FMemStack::Get());
	const FBoneContainer& Bones = GetRequiredBones();
	FCompactPose Pose;
	Pose.SetBoneContainer(&Bones);
	Pose.ResetToRefPose();
	FBlendedCurve Curves;
	Curves.InitFrom(Bones);
	UE::Anim::FStackAttributeContainer Attributes;
	FAnimationPoseData Data(Pose, Curves, Attributes);
	Clip.GetAnimationPose(Data, FAnimExtractContext(Time, false));

	TArray<FTransform> Found;
	for (const FName& Name : BoneNames)
	{
		Found.Add(InModel(Pose, FindBone(Pose, Name)));
	}
	return Found;
}

void UClipAnimInstance::LearnGrip(const UAnimSequence* Clip)
{
	if (Clip)
	{
		const TArray<FTransform> Hands = LookAt(*Clip, 0.0, { LeftHand, RightHand });
		State.Grip = Hands[0].GetRelativeTransform(Hands[1]);
	}
}

FStrideShape UClipAnimInstance::FindShape(const UAnimSequence& Clip)
{
	static TMap<FName, FStrideShape> Shapes; // shared by every character, since they use the same clips
	if (const FStrideShape* Known = Shapes.Find(Clip.GetFName()))
	{
		return *Known;
	}

	// How much higher the left foot is than the right one, all through the clip.
	double Lift[LooksPerClip];
	for (int32 Look = 0; Look < LooksPerClip; ++Look)
	{
		const TArray<FTransform> Feet = LookAt(Clip, Clip.GetPlayLength() * Look / LooksPerClip, { FName(TEXT("foot_l")), FName(TEXT("foot_r")) });
		Lift[Look] = Feet[0].GetLocation().Z - Feet[1].GetLocation().Z;
	}

	// That goes up and down once for every pair of steps. The wave that fits best gives their number and where they start.
	FStrideShape Shape;
	double Best = 0.0;
	for (int32 Steps = 1; Steps <= 6; ++Steps)
	{
		double Real = 0.0, Other = 0.0;
		for (int32 Look = 0; Look < LooksPerClip; ++Look)
		{
			const double Angle = UE_DOUBLE_TWO_PI * Steps * Look / LooksPerClip;
			Real += Lift[Look] * FMath::Cos(Angle);
			Other += Lift[Look] * FMath::Sin(Angle);
		}
		if (const double Fit = FMath::Square(Real) + FMath::Square(Other); Fit > Best)
		{
			Best = Fit;
			Shape.Steps = Steps;
			Shape.Offset = FMath::Atan2(Other, Real) / UE_DOUBLE_TWO_PI;
		}
	}
	return Shapes.Add(Clip.GetFName(), Shape);
}

void UClipAnimInstance::PlayStrides(TConstArrayView<TObjectPtr<UAnimSequence>> Walk, float WalkClipSpeed, TConstArrayView<TObjectPtr<UAnimSequence>> Run, float RunClipSpeed, double AngleDegrees, float Speed, float DeltaSeconds)
{
	// Between two of the eight directions, and between walking and running.
	const double Direction = FMath::Fmod(AngleDegrees + 360.0, 360.0) / 45.0;
	const int32 First = FMath::FloorToInt32(Direction) % 8;
	const int32 Second = (First + 1) % 8;
	const float Turned = static_cast<float>(Direction - FMath::FloorToDouble(Direction));
	const float Running = FMath::Clamp((Speed - WalkClipSpeed) / (RunClipSpeed - WalkClipSpeed), 0.0f, 1.0f);

	TMap<const UAnimSequence*, float> Wanted;
	const auto Want = [&Wanted](const UAnimSequence* Clip, float Weight)
	{
		if (Clip && Weight > 0.0f)
		{
			Wanted.FindOrAdd(Clip) += Weight;
		}
	};
	Want(Walk[First], (1.0f - Turned) * (1.0f - Running));
	Want(Walk[Second], Turned * (1.0f - Running));
	Want(Run[First], (1.0f - Turned) * Running);
	Want(Run[Second], Turned * Running);

	const bool bWasStanding = State.StrideWeight <= 0.0f;
	for (const TPair<const UAnimSequence*, float>& Each : Wanted)
	{
		StrideWeights.FindOrAdd(Each.Key, 0.0f);
	}
	State.Strides.Reset();
	double StepsPerSecond = 0.0;
	float Total = 0.0f;
	for (auto Each = StrideWeights.CreateIterator(); Each; ++Each)
	{
		const float Goal = Wanted.FindRef(Each->Key);
		Each->Value = bWasStanding ? Goal : FMath::FInterpTo(Each->Value, Goal, DeltaSeconds, StrideFadeSpeed);
		if (Each->Value < 0.02f && Goal <= 0.0f)
		{
			Each.RemoveCurrent();
			continue;
		}
		const FStrideShape Shape = FindShape(*Each->Key);
		const bool bRun = Run.Contains(Each->Key);
		StepsPerSecond += Each->Value * Shape.Steps / Each->Key->GetPlayLength() * Speed / (bRun ? RunClipSpeed : WalkClipSpeed);
		Total += Each->Value;
		State.Strides.Add({ Each->Key, Shape, Each->Value });
	}
	State.StrideWeight = FMath::FInterpConstantTo(State.StrideWeight, 1.0f, DeltaSeconds, 6.0f);
	WalkOn(StepsPerSecond / FMath::Max(Total, 0.01f) * DeltaSeconds);
}

void UClipAnimInstance::PlayTurn(const UAnimSequence* Clip, float Weight, float StepsPerSecond, float DeltaSeconds)
{
	if (Clip)
	{
		StrideWeights.Reset();
		State.Strides.Reset();
		State.Strides.Add({ Clip, FindShape(*Clip), 1.0f });
		State.StrideWeight = FMath::FInterpConstantTo(State.StrideWeight, Weight, DeltaSeconds, 5.0f);
		WalkOn(StepsPerSecond * DeltaSeconds);
	}
}

void UClipAnimInstance::StopStrides(float DeltaSeconds)
{
	State.StrideWeight = FMath::FInterpConstantTo(State.StrideWeight, 0.0f, DeltaSeconds, 5.0f);
	if (State.StrideWeight <= 0.0f)
	{
		State.Strides.Reset();
		StrideWeights.Reset();
	}
}

void UClipAnimInstance::WalkOn(double Steps)
{
	// The left foot is highest at 0 and the right one half a pair later. Each lands a little over a quarter after that.
	const double Before = State.Step;
	State.Step += Steps;
	if (State.StrideWeight > 0.4f)
	{
		for (const bool bLeft : { true, false })
		{
			const double Down = bLeft ? 0.3 : 0.8;
			if (FMath::FloorToDouble(State.Step - Down) > FMath::FloorToDouble(Before - Down))
			{
				OnFootDown(bLeft);
			}
		}
	}
}

// ---------------------------------------------------------------- building the pose, on the animation thread

void FClipAnimProxy::EvaluateTrack(const FClipTrack& Track, FPoseContext& Output)
{
	Output.ResetToRefPose();
	for (int32 Index = 0; Index < Track.Clips.Num(); ++Index)
	{
		const FPlayingClip& Playing = Track.Clips[Index];
		FPoseContext Over(this);
		Over.ResetToRefPose();
		FAnimationPoseData Data(Over);
		Playing.Clip->GetAnimationPose(Data, FAnimExtractContext(Playing.Time, false, FDeltaTimeRecord(), Playing.bLoop));
		if (!Playing.bTravels)
		{
			HoldRoot(Over.Pose);
		}
		if (Index == 0)
		{
			Output.Pose.CopyBonesFrom(Over.Pose);
		}
		else
		{
			BlendPose(Output.Pose, Over.Pose, FMath::SmoothStep(0.0f, 1.0f, Playing.Weight));
		}
	}
}

void FClipAnimProxy::EvaluateStrides(FPoseContext& Output)
{
	float Total = 0.0f;
	for (const FStrideClip& Stride : State.Strides)
	{
		const double Place = FMath::Frac((State.Step + Stride.Shape.Offset) / Stride.Shape.Steps);
		FPoseContext Each(this);
		Each.ResetToRefPose();
		FAnimationPoseData Data(Each);
		Stride.Clip->GetAnimationPose(Data, FAnimExtractContext(Place * Stride.Clip->GetPlayLength(), false, FDeltaTimeRecord(), true));
		HoldRoot(Each.Pose);
		Total += Stride.Weight;
		if (Total <= Stride.Weight)
		{
			Output.Pose.CopyBonesFrom(Each.Pose);
		}
		else
		{
			BlendPose(Output.Pose, Each.Pose, Stride.Weight / Total);
		}
	}
}

void FClipAnimProxy::AddOnTop(const FClipTrack& Track, FPoseContext& Output)
{
	for (int32 Index = 0; Index < Track.Clips.Num(); ++Index)
	{
		// A clip fades out as fast as the one after it fades in.
		const FPlayingClip& Playing = Track.Clips[Index];
		const float Weight = Playing.Weight * (Track.Clips.IsValidIndex(Index + 1) ? 1.0f - Track.Clips[Index + 1].Weight : 1.0f);
		if (Weight <= 0.0f || !Playing.Clip->IsValidAdditive())
		{
			continue;
		}
		FPoseContext Extra(this, true);
		Extra.ResetToAdditiveIdentity();
		FAnimationPoseData ExtraData(Extra);
		Playing.Clip->GetAnimationPose(ExtraData, FAnimExtractContext(Playing.Time, false));
		FAnimationPoseData Data(Output);
		FAnimationRuntime::AccumulateAdditivePose(Data, ExtraData, Weight, Playing.Clip->GetAdditiveAnimType());
	}
	Output.Pose.NormalizeRotations();
}

void FClipAnimProxy::TurnBody(FCompactPose& Pose, const FCompactPose* Upper) const
{
	const FCompactPoseBoneIndex Spine = FindBone(Pose, SpineBone);
	if (!Spine.IsValid())
	{
		return;
	}

	// The chest looks where the clip for the arms says, however the hips swing below it.
	FQuat Chest = InModel(Pose, Spine).GetRotation();
	if (Upper)
	{
		Chest = FQuat::Slerp(Chest, InModel(*Upper, Spine).GetRotation(), State.UpperWeight);

		// Parents always come before their children, so one pass finds every bone above the first spine bone.
		TArray<bool, TInlineAllocator<128>> IsAbove;
		IsAbove.SetNumZeroed(Pose.GetNumBones());
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Bone);
			IsAbove[Bone.GetInt()] = Parent.IsValid() && (Parent == Spine || IsAbove[Parent.GetInt()]);
			if (IsAbove[Bone.GetInt()])
			{
				Pose[Bone].BlendWith((*Upper)[Bone], State.UpperWeight);
			}
		}
	}

	const FCompactPoseBoneIndex Root(0);
	const FQuat Hips(FVector::ZAxisVector, FMath::DegreesToRadians(State.LegYaw));
	Pose[Root].SetRotation((Hips * Pose[Root].GetRotation()).GetNormalized());
	Pose[Spine].SetRotation((InModel(Pose, Pose.GetParentBoneIndex(Spine)).GetRotation().Inverse() * Chest).GetNormalized());

	if (!FMath::IsNearlyZero(State.AimPitch))
	{
		for (const FSpinePart& Part : SpineParts)
		{
			// The mannequin faces +Y, so looking up is a turn around X.
			TurnBone(Pose, Part.Bone, FQuat(FVector::XAxisVector, FMath::DegreesToRadians(State.AimPitch * Part.Share)));
		}
	}
}

void FClipAnimProxy::HoldGrip(FCompactPose& Pose) const
{
	const FCompactPoseBoneIndex End = FindBone(Pose, LeftHand);
	const FCompactPoseBoneIndex Holder = FindBone(Pose, RightHand);
	if (!End.IsValid() || !Holder.IsValid())
	{
		return;
	}
	const FCompactPoseBoneIndex Joint = Pose.GetParentBoneIndex(End);
	const FCompactPoseBoneIndex Start = Pose.GetParentBoneIndex(Joint);
	const FTransform Shoulder = InModel(Pose, Pose.GetParentBoneIndex(Start));
	FTransform Upper = Pose[Start] * Shoulder;
	FTransform Lower = Pose[Joint] * Upper;
	FTransform Hand = Pose[End] * Lower;

	FTransform Goal = Hand;
	Goal.BlendWith(State.Grip * InModel(Pose, Holder), State.GripWeight);
	const FVector ElbowAim = Lower.GetLocation() + (Lower.GetLocation() - (Upper.GetLocation() + Hand.GetLocation()) * 0.5) * 10.0; // the elbow keeps bending the way it does
	AnimationCore::SolveTwoBoneIK(Upper, Lower, Hand, ElbowAim, Goal.GetLocation(), false, 1.0, 1.0);
	Hand.SetRotation(Goal.GetRotation());
	Pose[Start] = Upper.GetRelativeTransform(Shoulder);
	Pose[Joint] = Lower.GetRelativeTransform(Upper);
	Pose[End] = Hand.GetRelativeTransform(Lower);
}

bool FClipAnimProxy::Evaluate(FPoseContext& Output)
{
	EvaluateTrack(State.Body, Output);
	if (State.StrideWeight > 0.0f && !State.Strides.IsEmpty())
	{
		FPoseContext Moving(this);
		Moving.ResetToRefPose();
		EvaluateStrides(Moving);
		BlendPose(Output.Pose, Moving.Pose, FMath::SmoothStep(0.0f, 1.0f, State.StrideWeight));
	}

	if (State.UpperWeight > 0.0f && !State.Upper.Clips.IsEmpty())
	{
		FPoseContext Upper(this);
		EvaluateTrack(State.Upper, Upper);
		TurnBody(Output.Pose, &Upper.Pose);
	}
	else
	{
		TurnBody(Output.Pose, nullptr);
	}

	AddOnTop(State.Flinch, Output);
	AddOnTop(State.Recoil, Output);
	if (State.GripWeight > 0.0f)
	{
		HoldGrip(Output.Pose);
	}
	return true;
}
