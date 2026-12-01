// Copyright Ripe Run. All Rights Reserved.

#include "Animation/RRPirateAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BoneContainer.h"
#include "ReferenceSkeleton.h"

void URRPirateAnimInstance::PlayAction(UAnimSequence* Clip, bool bLoop, float Rate, bool bUpperBodyOnly)
{
	bActionUpper = bUpperBodyOnly;
	++ActionSerial;
	ActionAnim = Clip;
	bActionLoops = bLoop;
	ActionRate = Rate;
	ActionTarget = Clip ? 1.0f : 0.0f;
}

void URRPirateAnimInstance::StopAction()
{
	ActionTarget = 0.0f;
}

void URRPirateAnimInstance::NotifyLanded()
{
	++LandSerial;
}

FAnimInstanceProxy* URRPirateAnimInstance::CreateAnimInstanceProxy()
{
	return new FRRPirateAnimProxy(this);
}

void URRPirateAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

void FRRPirateAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const URRPirateAnimInstance* I = CastChecked<URRPirateAnimInstance>(InAnimInstance);
	Idle = I->IdleAnim;
	Run = I->RunAnim;
	Walk = I->WalkAnim;
	WalkClipSpeed = FMath::Max(I->WalkClipSpeed, 1.0f);
	MaxWalkPlayRate = I->MaxWalkPlayRate;
	WalkPhaseOffset = I->WalkPhaseOffset;
	JumpStart = I->JumpStartAnim;
	JumpLoop = I->JumpLoopAnim;
	JumpLand = I->JumpLandAnim;
	Action = I->ActionAnim;
	RunClipSpeed = FMath::Max(I->RunClipSpeed, 1.0f);
	MoveThreshold = I->MoveThreshold;
	MinPlayRate = I->MinPlayRate;
	MaxPlayRate = FMath::Max(I->MaxPlayRate, MinPlayRate);
	Crossfade = FMath::Max(I->Crossfade, 0.01f);
	GroundSpeed = I->GroundSpeed;
	bInAir = I->bInAir;
	ActionTarget = I->ActionTarget;
	ActionBlendSpeed = I->ActionBlendSpeed;
	ActionRate = I->ActionRate;
	bActionLoops = I->bActionLoops;
	bActionUpper = I->bActionUpper;
	UpperBodyRoot = I->UpperBodyRoot;
	ActionSerial = I->ActionSerial;
	LandSerial = I->LandSerial;
}

void FRRPirateAnimProxy::Update(float DeltaSeconds)
{
	FAnimInstanceProxy::Update(DeltaSeconds);
	auto Advance = [DeltaSeconds](double& T, const UAnimSequence* S, float Rate, bool bLoop)
	{
		if (!S)
		{
			return;
		}
		const double Len = FMath::Max((double)S->GetPlayLength(), (double)KINDA_SMALL_NUMBER);
		T += DeltaSeconds * Rate;
		T = bLoop ? FMath::Fmod(T, Len) : FMath::Min(T, Len - 0.001);
	};
	Advance(IdleTime, Idle, 1.0f, true);
	const float PlayRate = FMath::Clamp(GroundSpeed / RunClipSpeed, MinPlayRate, MaxPlayRate);
	if (Walk && Run)
	{
		// Walk below WalkTop, jog above JogBottom, a phase-synced blend between: one shared cycle phase, each clip
		// sampled at the same fraction of its loop, the cycle rate lerped between the two clips' speed-matched rates.
		const double RunLen = FMath::Max((double)Run->GetPlayLength(), (double)KINDA_SMALL_NUMBER);
		const double WalkLen = FMath::Max((double)Walk->GetPlayLength(), (double)KINDA_SMALL_NUMBER);
		const float WalkTop = WalkClipSpeed * MaxWalkPlayRate;
		const float JogBottom = FMath::Max(RunClipSpeed * MinPlayRate, WalkTop + 1.0f);
		LocoAlpha = FMath::Clamp((GroundSpeed - WalkTop) / (JogBottom - WalkTop), 0.0f, 1.0f);
		const double WalkRate = FMath::Clamp(GroundSpeed / WalkClipSpeed, MinPlayRate, MaxWalkPlayRate) / WalkLen;
		const double JogRate = PlayRate / RunLen;
		LocoPhase = FMath::Fmod(LocoPhase + DeltaSeconds * FMath::Lerp(WalkRate, JogRate, (double)LocoAlpha), 1.0);
		RunTime = LocoPhase * RunLen;
		WalkTime = FMath::Fmod(LocoPhase + WalkPhaseOffset + 1.0, 1.0) * WalkLen;
	}
	else
	{
		Advance(RunTime, Run, PlayRate, true);
	}

	if (bInAir && !bWasInAir)
	{
		AirTime = 0.0;
	}
	bWasInAir = bInAir;
	AirTime += DeltaSeconds;
	if (SeenLandSerial != LandSerial)
	{
		SeenLandSerial = LandSerial;
		LandTime = 0.0;
	}
	LandTime += DeltaSeconds;

	const float FadeRate = 1.0f / Crossfade;
	MoveWeight = FMath::FInterpConstantTo(MoveWeight, GroundSpeed > MoveThreshold ? 1.0f : 0.0f, DeltaSeconds, FadeRate);
	AirWeight = FMath::FInterpConstantTo(AirWeight, bInAir ? 1.0f : 0.0f, DeltaSeconds, FadeRate * 1.5f);

	if (SeenActionSerial != ActionSerial)
	{
		SeenActionSerial = ActionSerial;
		ActionTime = 0.0;
	}
	Advance(ActionTime, Action, ActionRate, bActionLoops);
	ActionWeight = FMath::FInterpConstantTo(ActionWeight, Action ? ActionTarget : 0.0f, DeltaSeconds, ActionBlendSpeed);
}

void FRRPirateAnimProxy::SampleInto(const UAnimSequence* Sequence, double Time, bool bLoop, FPoseContext& Pose) const
{
	FAnimationPoseData PoseData(Pose);
	Sequence->GetAnimationPose(PoseData, FAnimExtractContext(Time, false, FDeltaTimeRecord(), bLoop));
}

bool FRRPirateAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Idle || !Run)
	{
		return false;
	}
	// Ground: one clip at a time (idle or jog); the crossfade only spans the switch.
	FPoseContext Ground(Output);
	{
		FPoseContext A(Output), B(Output);
		SampleInto(Idle, IdleTime, true, A);
		if (Walk && LocoAlpha < 1.0f - KINDA_SMALL_NUMBER)
		{
			FPoseContext W(Output), J(Output);
			SampleInto(Walk, WalkTime, true, W);
			SampleInto(Run, RunTime, true, J);
			FAnimationPoseData Loco(B);
			FAnimationRuntime::BlendTwoPosesTogether(FAnimationPoseData(W), FAnimationPoseData(J), 1.0f - LocoAlpha, Loco);
		}
		else
		{
			SampleInto(Run, RunTime, true, B);
		}
		FAnimationPoseData Out(Ground);
		FAnimationRuntime::BlendTwoPosesTogether(FAnimationPoseData(A), FAnimationPoseData(B), 1.0f - MoveWeight, Out);
	}
	// Landing: a short Jump_Land over the ground pose.
	if (JumpLand && LandTime < JumpLand->GetPlayLength() * 0.6)
	{
		const float W = 1.0f - FMath::Clamp((float)(LandTime / (JumpLand->GetPlayLength() * 0.6)), 0.0f, 1.0f);
		FPoseContext L(Output);
		SampleInto(JumpLand, LandTime, false, L);
		FPoseContext Mixed(Output);
		FAnimationPoseData Out(Mixed);
		FAnimationRuntime::BlendTwoPosesTogether(FAnimationPoseData(Ground), FAnimationPoseData(L), 1.0f - W * (1.0f - MoveWeight * 0.6f), Out);
		Ground = Mixed;
	}
	FPoseContext Body(Output);
	if (AirWeight > KINDA_SMALL_NUMBER && JumpLoop)
	{
		FPoseContext Air(Output);
		const bool bStarting = JumpStart && AirTime < JumpStart->GetPlayLength();
		if (bStarting)
		{
			SampleInto(JumpStart, AirTime, false, Air);
		}
		else
		{
			SampleInto(JumpLoop, AirTime, true, Air);
		}
		FAnimationPoseData Out(Body);
		FAnimationRuntime::BlendTwoPosesTogether(FAnimationPoseData(Ground), FAnimationPoseData(Air), 1.0f - AirWeight, Out);
	}
	else
	{
		Body = Ground;
	}
	if (Action && ActionWeight > KINDA_SMALL_NUMBER && bActionUpper)
	{
		// Upper body from the action, legs and pelvis from locomotion: no foot sliding while picking on the run.
		FPoseContext ActionPose(Output);
		SampleInto(Action, ActionTime, bActionLoops, ActionPose);
		const FBoneContainer& BC = Output.Pose.GetBoneContainer();
		if (UpperWeights.Num() != Output.Pose.GetNumBones() || WeightsSerial != BC.GetSerialNumber())
		{
			WeightsSerial = BC.GetSerialNumber();
			const FReferenceSkeleton& Ref = BC.GetReferenceSkeleton();
			UpperWeights.SetNumZeroed(Output.Pose.GetNumBones());
			for (FCompactPoseBoneIndex Idx : Output.Pose.ForEachBoneIndex())
			{
				const int32 Self = BC.MakeMeshPoseIndex(Idx).GetInt();
				int32 MeshIdx = Self;
				float W = 0.0f;
				while (MeshIdx != INDEX_NONE)
				{
					if (Ref.GetBoneName(MeshIdx) == UpperBodyRoot)
					{
						W = MeshIdx == Self ? 0.5f : 1.0f;
						break;
					}
					MeshIdx = Ref.GetParentIndex(MeshIdx);
				}
				UpperWeights[Idx.GetInt()] = W;
			}
		}
		Output = Body;
		for (FCompactPoseBoneIndex Idx : Output.Pose.ForEachBoneIndex())
		{
			const float W = UpperWeights[Idx.GetInt()] * ActionWeight;
			if (W > 0.0f)
			{
				Output.Pose[Idx].BlendWith(ActionPose.Pose[Idx], W);
			}
		}
	}
	else if (Action && ActionWeight > KINDA_SMALL_NUMBER)
	{
		FPoseContext ActionPose(Output);
		SampleInto(Action, ActionTime, bActionLoops, ActionPose);
		FAnimationPoseData Out(Output);
		FAnimationRuntime::BlendTwoPosesTogether(FAnimationPoseData(Body), FAnimationPoseData(ActionPose), 1.0f - ActionWeight, Out);
	}
	else
	{
		Output = Body;
	}
	return true;
}
