// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Interfaces/RRInterfaces.h"
#include "RRGameMode.generated.h"

class URRMatchConfig;

/**
 * The match (P1): Ready (3-2-1-GO, input locked) -> Active (90 s tide, 3 sea falls, island progress)
 * -> Victory (dig up the chest) / Defeat (lost at sea / the tide came in) -> Restart [R].
 * -autoplay hands the pirate to the route bot; QA flags: -RRShots=1,6,14 -RREventShots -RRExit -RRDefeat[=Tide]
 * -RRSkill=0..1 -RRSeed=N -RRRuns=N -RRMeasure -RRPortrait=<arm>.
 */
UCLASS()
class RIPERUN_API ARRGameMode : public AGameModeBase, public IRRMatchInfo
{
	GENERATED_BODY()

public:
	ARRGameMode();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Config") TSoftObjectPtr<URRMatchConfig> ConfigAsset;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autoplay") bool bAutoplayActive = false;

	// IRRMatchInfo
	virtual const URRMatchConfig* RR_Config() const override;
	virtual ERRMatchState RR_State() const override { return State; }
	virtual ERRDefeatReason RR_DefeatReason() const override { return Reason; }
	virtual float RR_TimeLeft() const override { return TimeLeft; }
	virtual float RR_Elapsed() const override { return Elapsed; }
	virtual int32 RR_Falls() const override { return Falls; }
	virtual int32 RR_Island() const override { return Island; }
	virtual int32 RR_NumIslands() const override;
	virtual int32 RR_FruitEaten() const override { return FruitEaten; }
	virtual int32 RR_RipeEats() const override { return RipeEats; }
	virtual float RR_TideZ() const override;
	virtual bool RR_IsAutoplay() const override { return bAutoplayActive; }
	virtual void RR_RequestRestart() override;
	virtual void RR_AddTime(float Seconds) override;
	virtual void RR_ReportDig(float DigSeconds) override;
	virtual void RR_AddCoin(const FVector& Location) override;
	virtual int32 RR_Coins() const override { return Coins; }
	virtual int32 RR_TotalCoins() const override;
	virtual int32 RR_Stars() const override;
	/** Share of doubloons needed for the second star. Provisional (C8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StarCoinShare = 0.6f;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

private:
	void CheckCommandLineAutoplay();
	void SetupAutoplayController();
	void SetState(ERRMatchState NewState, ERRDefeatReason NewReason = ERRDefeatReason::None);
	void HandleSeaFall(APawn* Pawn);
	void FinishRespawn();
	void WriteTelemetry();
	void TakeShot(const FString& Tag);
	IRRCourse* Course() const;
	/** FactoryKit: the start screen and intro are done; the countdown may run. */
	UFUNCTION() void HandleFlowStart();
	UFUNCTION() void HandleHit(FVector Location, float Strength);
	float HitGrace = 0.0f;
	UFUNCTION() void HandleEaten(ERRFruitType Type, ERRRipeBand Band, FVector Location, float Duration);
	UFUNCTION() void HandleEventShot(FName PromptId, FText Text, FVector WorldLocation, bool bDanger);

	UPROPERTY(Transient) TObjectPtr<const URRMatchConfig> Config;
	ERRMatchState State = ERRMatchState::Ready;
	ERRDefeatReason Reason = ERRDefeatReason::None;
	float StateTime = 0.0f;
	float TimeLeft = 90.0f;
	float Elapsed = 0.0f;
	int32 CountdownShown = -1;
	int32 Falls = 0;
	int32 Island = 0;
	int32 BestIsland = 0;
	int32 FruitEaten = 0;
	int32 RipeEats = 0;
	int32 Coins = 0;
	bool bRespawning = false;
	float RespawnLeft = 0.0f;
	bool bDigging = false;
	float DigLeft = 0.0f;
	TArray<float> ShotTimes;
	int32 NextShot = 0;
	bool bEventShots = false;
	bool bExitAfter = false;
	float EndClock = 0.0f;
	/** True until the FactoryKit flow (start screen, intro) hands over to the countdown. */
	bool bWaitingForFlow = true;
	bool bFlowBegun = false;
	void ReloadForRestart();
	TWeakObjectPtr<APawn> SeaPawn;
	TArray<FString> Timeline;
};
