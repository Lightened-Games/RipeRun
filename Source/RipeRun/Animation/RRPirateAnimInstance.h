// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "RRPirateAnimInstance.generated.h"

class UAnimSequence;

/** Worker-thread side: one locomotion clip at a time with short crossfades, an air layer and an action layer. */
struct FRRPirateAnimProxy : public FAnimInstanceProxy
{
	FRRPirateAnimProxy() = default;
	explicit FRRPirateAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	void SampleInto(const UAnimSequence* Sequence, double Time, bool bLoop, FPoseContext& Pose) const;

	TObjectPtr<const UAnimSequence> Idle = nullptr;
	TObjectPtr<const UAnimSequence> Run = nullptr;
	TObjectPtr<const UAnimSequence> Walk = nullptr;
	TObjectPtr<const UAnimSequence> JumpStart = nullptr;
	TObjectPtr<const UAnimSequence> JumpLoop = nullptr;
	TObjectPtr<const UAnimSequence> JumpLand = nullptr;
	TObjectPtr<const UAnimSequence> Action = nullptr;
	float RunClipSpeed = 535.0f;
	float WalkClipSpeed = 94.0f;
	float MaxWalkPlayRate = 1.5f;
	float WalkPhaseOffset = 0.0f;
	float MoveThreshold = 40.0f;
	float MinPlayRate = 0.6f;
	float MaxPlayRate = 1.6f;
	float Crossfade = 0.15f;
	float GroundSpeed = 0.0f;
	bool bInAir = false;
	float ActionTarget = 0.0f;
	float ActionBlendSpeed = 8.0f;
	float ActionRate = 1.0f;
	bool bActionLoops = true;
	bool bActionUpper = false;
	uint32 ActionSerial = 0;
	uint32 LandSerial = 0;
	TArray<float> UpperWeights;
	uint16 WeightsSerial = 0;
	FName UpperBodyRoot = TEXT("spine_01");

	double IdleTime = 0.0;
	double RunTime = 0.0;
	double WalkTime = 0.0;
	double LocoPhase = 0.0;
	float LocoAlpha = 1.0f;
	double AirTime = 0.0;
	double LandTime = 100.0;
	double ActionTime = 0.0;
	float MoveWeight = 0.0f;
	float AirWeight = 0.0f;
	float ActionWeight = 0.0f;
	uint32 SeenActionSerial = 0;
	uint32 SeenLandSerial = 0;
	bool bWasInAir = false;
};

/**
 * Pirate locomotion with no AnimBlueprint (P38): idle or jog (never both at once, short crossfade), jog play rate =
 * ground speed / measured clip speed, jump start/loop/land layer, and one action clip at a time (pick, eat, hit, dig).
 */
UCLASS(Transient, Blueprintable)
class RIPERUN_API URRPirateAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

	friend struct FRRPirateAnimProxy;

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") TObjectPtr<UAnimSequence> IdleAnim;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") TObjectPtr<UAnimSequence> RunAnim;
	/** Walk tier (PlazaDuty recipe): slow approaches, starts, stops and heavy Iron steps use the walk, phase-synced with the jog. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") TObjectPtr<UAnimSequence> WalkAnim;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") TObjectPtr<UAnimSequence> JumpStartAnim;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") TObjectPtr<UAnimSequence> JumpLoopAnim;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") TObjectPtr<UAnimSequence> JumpLandAnim;

	/** Measured ground speed of the jog clip (planted-foot speed, Tools/Editor/probe_clip_speed.py). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float RunClipSpeed = 556.0f;
	/** Measured walk clip ground speed (Tools/Editor/probe_clip_speed2.py, contact-foot median). Provisional (C8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float WalkClipSpeed = 94.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MaxWalkPlayRate = 1.5f;
	/** Shifts the walk cycle against the jog cycle (0-1) if their footfalls are out of step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float WalkPhaseOffset = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MoveThreshold = 40.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MinPlayRate = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MaxPlayRate = 1.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Crossfade = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ActionBlendSpeed = 8.0f;
	/** Upper-body actions take this bone and its children from the action clip; legs keep the locomotion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FName UpperBodyRoot = TEXT("spine_01");

	UPROPERTY(Transient, BlueprintReadWrite, Category = "State") float GroundSpeed = 0.0f;
	UPROPERTY(Transient, BlueprintReadWrite, Category = "State") bool bInAir = false;

	UFUNCTION(BlueprintCallable, Category = "RipeRun") void PlayAction(UAnimSequence* Clip, bool bLoop, float Rate = 1.0f, bool bUpperBodyOnly = false);
	UFUNCTION(BlueprintCallable, Category = "RipeRun") void StopAction();
	UFUNCTION(BlueprintCallable, Category = "RipeRun") void NotifyLanded();
	UAnimSequence* GetAction() const { return ActionAnim; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ActionAnim;
	float ActionTarget = 0.0f;
	float ActionRate = 1.0f;
	bool bActionLoops = true;
	bool bActionUpper = false;
	uint32 ActionSerial = 0;
	uint32 LandSerial = 0;
};
