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

	// Crouching and leaning, in cm and degrees. The heights that come out have to match ShooterRules::Stance.
	const FSpinePart LeanParts[] = { { TEXT("spine_01"), 0.45 }, { TEXT("spine_02"), 0.3 }, { TEXT("spine_03"), 0.25 } };
	const FName PelvisBone(TEXT("pelvis"));
	const FName NeckBone(TEXT("neck_01"));
	constexpr double DuckDrop = 8.0;
	constexpr double DuckBend = 38.0;
	constexpr double DuckLook = 24.0;  // the neck bends back, to look ahead
	constexpr double HipsBack = 7.0;
	constexpr double HipsTilt = 14.0;
	constexpr double LeanTilt = 24.0;
	constexpr double LevelHead = 0.5;  // share of the tilt that the neck takes back
	constexpr double StepApart = 8.0;  // the feet, while standing still
	constexpr double StepWide = 4.0;
	constexpr double HeelLift = 48.0;  // of the foot behind
	constexpr double KneesOut = 0.35;
	constexpr double NearFootShare = 0.95; // of how far the hips move in a lean
	constexpr double FarFootShare = 0.35;
	constexpr double SideStepLift = 7.0;
	constexpr double LowStride = 0.65;      // crouched steps are shorter, and quicker for it
	constexpr double LowStepLift = 0.5;
	constexpr double StepOut = 12.0;       // of each foot from the middle
	constexpr double WalkRise = 12.0;      // the walk clips hold the hips lower, and the knees need room over the ground
	constexpr double DuckWalkRise = 4.0;   // walking while ducked, the hips rise even more
	constexpr double WalkBend = 9.0;       // and the back bends more to keep the head down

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

	/** Bends an arm or a leg so that its end gets to the goal and its joint points at a place. Both are in the model's own space. */
	void BendLimb(FCompactPose& Pose, FCompactPoseBoneIndex End, const FTransform& Goal, const FVector& JointAim)
	{
		const FCompactPoseBoneIndex Joint = Pose.GetParentBoneIndex(End);
		const FCompactPoseBoneIndex Start = Pose.GetParentBoneIndex(Joint);
		const FTransform Body = InModel(Pose, Pose.GetParentBoneIndex(Start));
		FTransform Upper = Pose[Start] * Body;
		FTransform Lower = Pose[Joint] * Upper;
		FTransform Tip = Pose[End] * Lower;
		AnimationCore::SolveTwoBoneIK(Upper, Lower, Tip, JointAim, Goal.GetLocation(), false, 1.0, 1.0);
		Tip.SetRotation(Goal.GetRotation());
		Pose[Start] = Upper.GetRelativeTransform(Body);
		Pose[Joint] = Lower.GetRelativeTransform(Upper);
		Pose[End] = Tip.GetRelativeTransform(Lower);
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
	State.Stance = {};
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
	WalkOn(StepsPerSecond / FMath::Max(Total, 0.01f) / FMath::Lerp(1.0, LowStride, static_cast<double>(State.Stance.Crouch)) * DeltaSeconds);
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

void FClipAnimProxy::HoldStance(FCompactPose& Pose) const
{
	const ShooterRules::Stance& Held = State.Stance;
	const FCompactPoseBoneIndex Pelvis = FindBone(Pose, PelvisBone);
	const FCompactPoseBoneIndex Feet[] = { FindBone(Pose, TEXT("foot_l")), FindBone(Pose, TEXT("foot_r")) };
	const FCompactPoseBoneIndex Balls[] = { FindBone(Pose, TEXT("ball_l")), FindBone(Pose, TEXT("ball_r")) };
	const bool bUpright = Held.Crouch + Held.Duck + FMath::Abs(Held.Lean) < 0.001f;
	if (bUpright || !Pelvis.IsValid() || !Feet[0].IsValid() || !Feet[1].IsValid() || !Balls[0].IsValid() || !Balls[1].IsValid())
	{
		return;
	}

	// The mannequin faces +Y and its left is +X. The legs may be turned away from that.
	const FQuat Legs(FVector::ZAxisVector, FMath::DegreesToRadians(State.LegYaw));
	const FVector Ahead = Legs.RotateVector(FVector::YAxisVector);
	const FVector Left = Legs.RotateVector(FVector::XAxisVector);
	const FTransform Stands[] = { InModel(Pose, Feet[0]), InModel(Pose, Feet[1]) };
	const FVector Toes[] = { InModel(Pose, Balls[0]).GetLocation(), InModel(Pose, Balls[1]).GetLocation() };
	FVector Knees[2]; // which way they bend in the clip
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FCompactPoseBoneIndex Knee = Pose.GetParentBoneIndex(Feet[Side]);
		const FVector Hip = InModel(Pose, Pose.GetParentBoneIndex(Knee)).GetLocation();
		Knees[Side] = (InModel(Pose, Knee).GetLocation() - (Hip + Stands[Side].GetLocation()) * 0.5).GetSafeNormal(UE_SMALL_NUMBER, Ahead);
	}

	// The hips sink, move over the foot on the side of the lean, and tilt. The back above them stays as it was.
	const FTransform Below = InModel(Pose, Pose.GetParentBoneIndex(Pelvis));
	const FQuat Tilt(Left, FMath::DegreesToRadians(-HipsTilt * Held.Crouch));
	FTransform Hips = Pose[Pelvis] * Below;
	Hips.SetRotation(Tilt * Hips.GetRotation());
	const FVector Aside = FVector::XAxisVector * -Held.HipsSide();
	const double LowWalk = Held.Crouch * State.StrideWeight;
	const double DuckWalk = LowWalk * Held.Duck;
	const double Drop = -(WalkRise * LowWalk + DuckWalkRise * DuckWalk) + Held.CrouchDrop * Held.Crouch + DuckDrop * Held.Duck + Held.LeanDrop * FMath::Abs(Held.Lean);
	Hips.AddToTranslation(Ahead * -HipsBack * Held.Crouch + Aside + FVector::ZAxisVector * -Drop);
	Pose[Pelvis] = Hips.GetRelativeTransform(Below);
	TurnBone(Pose, SpineBone, Tilt.Inverse());

	// Leaning turns around the line of the barrel, so the rifle still points at the same place.
	const double Pitch = FMath::DegreesToRadians(State.AimPitch);
	const FVector Barrel(0.0, FMath::Cos(Pitch), FMath::Sin(Pitch));
	for (const FSpinePart& Part : LeanParts)
	{
		const FQuat Duck(FVector::XAxisVector, FMath::DegreesToRadians(-(DuckBend * Held.Duck + WalkBend * DuckWalk) * Part.Share));
		const FQuat Lean(Barrel, FMath::DegreesToRadians(-LeanTilt * Held.Lean * Part.Share));
		TurnBone(Pose, Part.Bone, Lean * Duck);
	}
	TurnBone(Pose, NeckBone, FQuat(Barrel, FMath::DegreesToRadians(LeanTilt * LevelHead * Held.Lean)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(DuckLook * Held.Duck + WalkBend * DuckWalk)));

	// The feet stay on the ground and the knees bend. Standing still, one foot moves back and rises onto its toes.
	// A lean is a step to the side with the nearer foot.
	const double Still = Held.Crouch * (1.0 - State.StrideWeight);
	const double Stride = FMath::Lerp(1.0, LowStride, LowWalk);
	const double SideStep = 4.0 * FMath::Abs(Held.Lean) * (1.0 - FMath::Abs(Held.Lean)) * SideStepLift * (1.0 - State.StrideWeight);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FVector Out = Side == 0 ? Left : -Left;
		const double InFront = FVector::DotProduct(Stands[Side].GetLocation() - Stands[1 - Side].GetLocation(), Ahead);
		const double Behind = FMath::Clamp(0.5 - InFront / 20.0, 0.0, 1.0);
		const FQuat Heel(Left, FMath::DegreesToRadians(-HeelLift * Behind * Still));
		const bool bNear = (Side == 0) == (Held.Lean < 0.0f);
		const double Share = FMath::Lerp(bNear ? NearFootShare : FarFootShare, 1.0, static_cast<double>(State.StrideWeight));
		FTransform Foot = Stands[Side];
		Foot.SetLocation(Toes[Side] + Heel.RotateVector(Foot.GetLocation() - Toes[Side])
			+ (Ahead * FMath::Lerp(StepApart, -StepApart, Behind) + Out * StepWide) * Still
			+ (Ahead * FVector::DotProduct(Toes[Side], Ahead) + Out * (FVector::DotProduct(Toes[Side], Out) - StepOut)) * (Stride - 1.0)
			- FVector::ZAxisVector * (FMath::Max(Toes[Side].Z, 0.0) * (1.0 - LowStepLift) * LowWalk)
			+ Aside * Share + FVector::ZAxisVector * (bNear ? SideStep : 0.0));
		Foot.SetRotation(Heel * Foot.GetRotation());
		const FVector Hip = InModel(Pose, Pose.GetParentBoneIndex(Pose.GetParentBoneIndex(Feet[Side]))).GetLocation();
		// The knee points ahead of a leg that hangs down, and turns with the leg. With the foot far behind it points at the ground.
		const FQuat Leg = FQuat::FindBetweenNormals(-FVector::ZAxisVector, (Foot.GetLocation() - Hip).GetSafeNormal());
		const FVector Knee = FMath::Lerp(Knees[Side], Leg.RotateVector((Ahead + Out * KneesOut).GetSafeNormal()), static_cast<double>(Held.Crouch));
		BendLimb(Pose, Feet[Side], Foot, (Hip + Foot.GetLocation()) * 0.5 + Knee * 100.0);
		TurnBone(Pose, Side == 0 ? TEXT("ball_l") : TEXT("ball_r"), Heel.Inverse()); // the toes stay flat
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
	const FTransform Hand = InModel(Pose, End);
	const FCompactPoseBoneIndex Joint = Pose.GetParentBoneIndex(End);
	const FVector Elbow = InModel(Pose, Joint).GetLocation();
	const FVector Shoulder = InModel(Pose, Pose.GetParentBoneIndex(Joint)).GetLocation();
	FTransform Goal = Hand;
	Goal.BlendWith(State.Grip * InModel(Pose, Holder), State.GripWeight);
	BendLimb(Pose, End, Goal, Elbow + (Elbow - (Shoulder + Hand.GetLocation()) * 0.5) * 10.0); // the elbow keeps bending the way it does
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
	HoldStance(Output.Pose);

	AddOnTop(State.Flinch, Output);
	AddOnTop(State.Recoil, Output);
	if (State.GripWeight > 0.0f)
	{
		HoldGrip(Output.Pose);
	}
	return true;
}
