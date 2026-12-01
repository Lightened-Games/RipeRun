// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Data/RRTypes.h"
#include "RRBasketSim.generated.h"

/** Ripening numbers (new system N1). Shared by the basket, the trees and the bot's predictions. */
USTRUCT(BlueprintType)
struct FRRRipenTuning
{
	GENERATED_BODY()

	/** Ripeness per second for a fruit in the basket with no ripe neighbours (green to ripe alone is about 37 s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float BaseRate = 0.012f;
	/** Ripeness per second for fruit still hanging on a tree (slower: it ripens fastest packed in the basket). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float TreeRate = 0.004f;
	/** Extra rate per adjacent ripe or overripe neighbour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float RipeNeighbourBonus = 0.030f;
	/** Extra rate from an adjacent golden fruit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float GoldenNeighbourBonus = 0.30f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float RipeThreshold = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float OverripeThreshold = 0.80f;
	/** Fixed simulation step (s) so seeds replay identically rendered or headless. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Step = 1.0f / 30.0f;
};

USTRUCT(BlueprintType)
struct FRRBasketSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Basket") ERRFruitType Type = ERRFruitType::None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Basket") float Ripeness = 0.0f;

	bool IsEmpty() const { return Type == ERRFruitType::None; }
};

/** Pure basket state with no engine dependencies: Step() is the whole neighbour-ripening rule. */
struct RIPERUN_API FRRBasketSim
{
	TArray<FRRBasketSlot> Slots;

	static ERRRipeBand BandOf(float Ripeness, const FRRRipenTuning& T)
	{
		return Ripeness >= T.OverripeThreshold ? ERRRipeBand::Overripe : (Ripeness >= T.RipeThreshold ? ERRRipeBand::Ripe : ERRRipeBand::Green);
	}

	/** Rate for slot I given its neighbours. Golden fruit never ripens itself. */
	float RateOf(int32 I, const FRRRipenTuning& T) const;

	/** Advance by Dt seconds (one call = one integration step). Writes band changes as (slot, new band) pairs. */
	void Step(float Dt, const FRRRipenTuning& T, TArray<TPair<int32, ERRRipeBand>>* OutChanges = nullptr);

	/** Copy, then advance by Seconds in fixed steps (bot and HUD forecast). */
	FRRBasketSim Predict(float Seconds, const FRRRipenTuning& T) const;
};
