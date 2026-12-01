// Copyright Ripe Run. All Rights Reserved.

#include "Data/RRBasketSim.h"

float FRRBasketSim::RateOf(int32 I, const FRRRipenTuning& T) const
{
	if (!Slots.IsValidIndex(I) || Slots[I].IsEmpty() || Slots[I].Type == ERRFruitType::Golden)
	{
		return 0.0f;
	}
	float Rate = T.BaseRate;
	for (const int32 N : { I - 1, I + 1 })
	{
		if (!Slots.IsValidIndex(N) || Slots[N].IsEmpty())
		{
			continue;
		}
		if (Slots[N].Type == ERRFruitType::Golden)
		{
			Rate += T.GoldenNeighbourBonus;
		}
		else if (Slots[N].Ripeness >= T.RipeThreshold)
		{
			Rate += T.RipeNeighbourBonus;
		}
	}
	return Rate;
}

void FRRBasketSim::Step(float Dt, const FRRRipenTuning& T, TArray<TPair<int32, ERRRipeBand>>* OutChanges)
{
	TArray<float, TInlineAllocator<8>> Rates;
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		Rates.Add(RateOf(I, T));
	}
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		if (Slots[I].IsEmpty() || Rates[I] <= 0.0f)
		{
			continue;
		}
		const ERRRipeBand Before = BandOf(Slots[I].Ripeness, T);
		Slots[I].Ripeness = FMath::Min(1.0f, Slots[I].Ripeness + Rates[I] * Dt);
		const ERRRipeBand After = BandOf(Slots[I].Ripeness, T);
		if (OutChanges && After != Before)
		{
			OutChanges->Add(TPair<int32, ERRRipeBand>(I, After));
		}
	}
}

FRRBasketSim FRRBasketSim::Predict(float Seconds, const FRRRipenTuning& T) const
{
	FRRBasketSim Copy = *this;
	const float StepLen = FMath::Max(T.Step, 0.005f);
	for (float Left = Seconds; Left > 0.0f; Left -= StepLen)
	{
		Copy.Step(FMath::Min(StepLen, Left), T);
	}
	return Copy;
}
