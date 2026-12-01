// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Data/RRBasketSim.h"
#include "RRBasketComponent.generated.h"

/**
 * The basket (new system N1): a row of slots where fruit keeps ripening, faster beside ripe or golden neighbours.
 * Works on any actor. Broadcasts every change on the event bus; the HUD and the back-basket meshes only listen.
 */
UCLASS(ClassGroup = (RipeRun), meta = (BlueprintSpawnableComponent))
class RIPERUN_API URRBasketComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URRBasketComponent();

	/** Overrides the config's slot count when > 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 SlotsOverride = 0;

	/** Put a fruit in the preferred slot, or the nearest free one. Returns the slot or INDEX_NONE when full. */
	int32 Add(ERRFruitType Type, float Ripeness, int32 PreferredSlot);
	/** Take the fruit out of a slot. */
	bool Remove(int32 Slot, FRRBasketSlot& Out);
	void Select(int32 Slot);
	void Cycle(int32 Direction);

	int32 GetSelected() const { return Selected; }
	int32 Num() const { return Sim.Slots.Num(); }
	const FRRBasketSlot& GetSlot(int32 Slot) const { return Sim.Slots[Slot]; }
	bool IsEmptySlot(int32 Slot) const { return !Sim.Slots.IsValidIndex(Slot) || Sim.Slots[Slot].IsEmpty(); }
	ERRRipeBand BandOf(int32 Slot) const;
	bool IsFull() const;
	const FRRBasketSim& GetSim() const { return Sim; }
	const FRRRipenTuning& GetTuning() const;
	/** Current ripening rate of a slot (HUD shows a "racing" tick when a neighbour speeds it up). */
	float RateOf(int32 Slot) const { return Sim.RateOf(Slot, GetTuning()); }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	FRRBasketSim Sim;
	int32 Selected = 0;
	float Accum = 0.0f;
};
