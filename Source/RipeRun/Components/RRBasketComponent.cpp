// Copyright Ripe Run. All Rights Reserved.

#include "Components/RRBasketComponent.h"
#include "Data/RRMatchConfig.h"
#include "Framework/RREventSubsystem.h"
#include "Interfaces/RRInterfaces.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Actor.h"

#define LOCTEXT_NAMESPACE "RipeRun"

URRBasketComponent::URRBasketComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

const FRRRipenTuning& URRBasketComponent::GetTuning() const
{
	return URRMatchConfig::Get(this)->Ripen;
}

void URRBasketComponent::BeginPlay()
{
	Super::BeginPlay();
	const int32 Count = SlotsOverride > 0 ? SlotsOverride : URRMatchConfig::Get(this)->BasketSlots;
	Sim.Slots.SetNum(FMath::Max(1, Count));
	Selected = 0;
}

ERRRipeBand URRBasketComponent::BandOf(int32 Slot) const
{
	return Sim.Slots.IsValidIndex(Slot) ? FRRBasketSim::BandOf(Sim.Slots[Slot].Ripeness, GetTuning()) : ERRRipeBand::Green;
}

bool URRBasketComponent::IsFull() const
{
	for (const FRRBasketSlot& S : Sim.Slots)
	{
		if (S.IsEmpty())
		{
			return false;
		}
	}
	return true;
}

int32 URRBasketComponent::Add(ERRFruitType Type, float Ripeness, int32 PreferredSlot)
{
	int32 Best = INDEX_NONE;
	if (Sim.Slots.IsValidIndex(PreferredSlot) && Sim.Slots[PreferredSlot].IsEmpty())
	{
		Best = PreferredSlot;
	}
	else
	{
		int32 BestDist = MAX_int32;
		for (int32 I = 0; I < Sim.Slots.Num(); ++I)
		{
			const int32 D = FMath::Abs(I - PreferredSlot);
			if (Sim.Slots[I].IsEmpty() && D < BestDist)
			{
				BestDist = D;
				Best = I;
			}
		}
	}
	if (Best == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	Sim.Slots[Best].Type = Type;
	Sim.Slots[Best].Ripeness = FMath::Clamp(Ripeness, 0.0f, 1.0f);
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnBasketChanged.Broadcast();
	}
	return Best;
}

bool URRBasketComponent::Remove(int32 Slot, FRRBasketSlot& Out)
{
	if (!Sim.Slots.IsValidIndex(Slot) || Sim.Slots[Slot].IsEmpty())
	{
		return false;
	}
	Out = Sim.Slots[Slot];
	Sim.Slots[Slot] = FRRBasketSlot();
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnBasketChanged.Broadcast();
	}
	return true;
}

void URRBasketComponent::Select(int32 Slot)
{
	if (!Sim.Slots.IsValidIndex(Slot))
	{
		return;
	}
	Selected = Slot;
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnSlotSelected.Broadcast(Selected);
	}
}

void URRBasketComponent::Cycle(int32 Direction)
{
	const int32 N = Sim.Slots.Num();
	if (N > 0)
	{
		Select(((Selected + (Direction >= 0 ? 1 : -1)) % N + N) % N);
	}
}

void URRBasketComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const UWorld* World = GetWorld();
	const IRRMatchInfo* Match = World ? Cast<IRRMatchInfo>(World->GetAuthGameMode()) : nullptr;
	if (Match && Match->RR_State() != ERRMatchState::Active)
	{
		return;
	}
	const FRRRipenTuning& T = GetTuning();
	const float StepLen = FMath::Max(T.Step, 0.005f);
	Accum += DeltaTime;
	TArray<TPair<int32, ERRRipeBand>> Changes;
	while (Accum >= StepLen)
	{
		Accum -= StepLen;
		Sim.Step(StepLen, T, &Changes);
	}
	if (Changes.Num() == 0)
	{
		return;
	}
	URREventSubsystem* E = URREventSubsystem::Get(this);
	if (!E)
	{
		return;
	}
	const FVector Where = GetOwner() ? GetOwner()->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f) : FVector::ZeroVector;
	for (const TPair<int32, ERRRipeBand>& C : Changes)
	{
		E->OnBandChanged.Broadcast(C.Key, Sim.Slots[C.Key].Type, C.Value);
		if (C.Value == ERRRipeBand::Ripe)
		{
			E->PromptOnce(TEXT("FirstRipe"), LOCTEXT("PromptRipe", "RIPE  \u00B7  F  EAT AT THE SHORE"), Where);
		}
		else if (C.Value == ERRRipeBand::Overripe)
		{
			E->PromptOnce(TEXT("FirstOverripe"), LOCTEXT("PromptOverripe", "OVERRIPE  \u00B7  Q  TOSS IT"), Where, true);
		}
	}
}

#undef LOCTEXT_NAMESPACE
