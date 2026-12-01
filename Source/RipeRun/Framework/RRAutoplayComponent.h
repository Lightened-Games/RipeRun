// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Data/RRTypes.h"
#include "RRAutoplayComponent.generated.h"

class URRBasketComponent;
class IRRPlayerInput;

/**
 * The autoplay bot (P22 + P46). Plays the route in the config's BotRoute table through IRRPlayerInput, exactly
 * like a human (the legend rows light up). Waits on the basket until a fruit is ripe before eating it at a shore.
 * -RRSkill=0..1 adds reaction delay and launch-point noise; -RRDefeat walks into the sea (or idles with =Tide).
 */
UCLASS(ClassGroup = (RipeRun), meta = (BlueprintSpawnableComponent))
class RIPERUN_API URRAutoplayComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URRAutoplayComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Skill = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MaxReactionDelay = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MaxAimNoise = 70.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float JumpHoldSeconds = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StepTimeout = 14.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float WaitBandTimeout = 20.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StuckDistance = 30.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StuckSeconds = 0.7f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ActionPause = 0.35f;
	/** Stick input used to turn toward an eat/toss direction: small, so the pirate turns on the spot instead of stepping (a 0.35 step walked him into the sea). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FaceInputScale = 0.04f;
	/** Stops ease in over this distance (cm): the stick eases off like a player, and a frame hitch cannot carry him metres past the stop (sea at the frost shore). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ArriveSlowRadius = 160.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ArriveMinInput = 0.35f;
	/** Dodge: leave any danger ring (cannon) this far past its edge, leaning toward the current goal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DodgeMargin = 110.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DodgeGoalBias = 0.6f;
	/** Once dodging, keep going until this much further out (no flicker at the ring edge). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DodgeExitExtra = 90.0f;
	/** Showcase: this many cannon rings are ignored (the film shows a hit and the recovery). -RRTakeHits=N overrides. Provisional (C8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 ShowcaseTakeHits = 0; // clean recording run (user 2026-11-16): no planned mistakes

	/** Hop a ground hazard (barrel, crab, trap) when it is this close ahead past its radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HopDistance = 120.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StompJumpDistance = 210.0f;
	/** Showcase: this many snap traps are walked into. Provisional (C8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 ShowcaseTrapHits = 0;
	/** Showcase cannon hits only from this island on (an early knock into the sea would cost the fork's fruit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 ShowcaseHitFromIsland = 6;

	bool IsBotActive() const { return bBotActive; }
	void NotifyRespawn(int32 Island);

	virtual void Activate(bool bReset = false) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	IRRPlayerInput* Avatar() const;
	URRBasketComponent* Basket() const;
	APawn* Pawn() const;
	void Steer(const FVector& Target, float Scale = 1.0f);
	bool Dodge(const FVector& Loc, const FVector& Goal);
	void Advance();
	void LoadRoute();

	TArray<FRRBotStepRow> Steps;
	int32 Index = 0;
	float StepTime = 0.0f;
	float Delay = 0.0f;
	bool bBotActive = false;
	bool bActionDone = false;
	bool bLeftGround = false;
	bool bDefeatSea = false;
	bool bDefeatTide = false;
	bool bDodging = false;
	int32 Dodges = 0;
	TArray<FVector2D> MisreadRings;
	TArray<FVector2D> TrapsTaken;
	float HopClock = 0.0f;
	float LastJumpPress = 0.0f;
	int32 SkipEatSlot = INDEX_NONE;
	int32 PickRetries = 0;
	bool bRetrying = false;
	FVector RetryGoal = FVector::ZeroVector;
	bool FindOtherSpot(const FVector& Loc, FVector& OutStand) const;
	int32 PickFilledBefore = 0;
	FVector Noise = FVector::ZeroVector;
	FVector StuckFrom = FVector::ZeroVector;
	float StuckClock = 0.0f;
	float JumpRelease = -1.0f;
};
