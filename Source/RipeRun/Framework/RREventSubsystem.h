// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Data/RRTypes.h"
#include "RREventSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRROnMatchState, ERRMatchState, State, ERRDefeatReason, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRROnCountdown, int32, SecondsLeft);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRROnSeaFall, int32, Falls, FVector, Location);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRROnIsland, int32, Island, int32, Total);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FRROnPicked, ERRFruitType, Type, float, Ripeness, int32, Slot, FVector, Location);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FRROnBasketChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FRROnBand, int32, Slot, ERRFruitType, Type, ERRRipeBand, Band);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRROnSlotSelected, int32, Slot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FRROnEaten, ERRFruitType, Type, ERRRipeBand, Band, FVector, Location, float, Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRROnPowerEnded, ERRFruitType, Type, ERRRipeBand, Band);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRROnFxAt, FVector, Location, float, Strength);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FRROnSplat, ERRFruitType, Type, FVector, Location, AActor*, Splat);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRROnBarricade, FVector, Location, bool, bBroken);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRROnKey, FName, KeyId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FRROnPrompt, FName, PromptId, FText, Text, FVector, WorldLocation, bool, bDanger);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRROnNotice, FText, Text, bool, bDanger);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRROnTimeBonus, float, Seconds, FVector, Location);

/**
 * The match event bus. Gameplay broadcasts here; the HUD, audio, VFX and camera juice only listen
 * (no actor touches a widget). One instance per world.
 */
UCLASS()
class RIPERUN_API URREventSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static URREventSubsystem* Get(const UObject* WorldContext);

	UPROPERTY(BlueprintAssignable) FRROnMatchState OnMatchState;
	UPROPERTY(BlueprintAssignable) FRROnCountdown OnCountdown;
	UPROPERTY(BlueprintAssignable) FRROnSeaFall OnSeaFall;
	UPROPERTY(BlueprintAssignable) FRROnIsland OnIsland;
	UPROPERTY(BlueprintAssignable) FRROnPicked OnPicked;
	UPROPERTY(BlueprintAssignable) FRROnBasketChanged OnBasketChanged;
	UPROPERTY(BlueprintAssignable) FRROnBand OnBandChanged;
	UPROPERTY(BlueprintAssignable) FRROnSlotSelected OnSlotSelected;
	UPROPERTY(BlueprintAssignable) FRROnEaten OnEaten;
	UPROPERTY(BlueprintAssignable) FRROnPowerEnded OnPowerEnded;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnJumped;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnLanded;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnFootstep;
	/** A cannonball landed (location, blast radius). */
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnCannonImpact;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnTossed;
	UPROPERTY(BlueprintAssignable) FRROnSplat OnSplat;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnGullTelegraph;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnGullDive;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnPlayerHit;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnIceStrip;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnFrozen;
	UPROPERTY(BlueprintAssignable) FRROnBarricade OnBarricade;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnDig;
	UPROPERTY(BlueprintAssignable) FRROnFxAt OnTreasure;
	UPROPERTY(BlueprintAssignable) FRROnTimeBonus OnTimeBonus;
	UPROPERTY(BlueprintAssignable) FRROnKey OnKey;
	UPROPERTY(BlueprintAssignable) FRROnPrompt OnPrompt;
	UPROPERTY(BlueprintAssignable) FRROnNotice OnNotice;

	/** Fires each first-time prompt once per round (8.7.6: teach each mechanic once, in context). */
	bool PromptOnce(FName PromptId, const FText& Text, const FVector& WorldLocation, bool bDanger = false);
	bool WasPrompted(FName PromptId) const { return Prompted.Contains(PromptId); }

private:
	TSet<FName> Prompted;
};
