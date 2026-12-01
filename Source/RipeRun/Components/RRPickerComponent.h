// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Data/RRTypes.h"
#include "RRPickerComponent.generated.h"

class URRBasketComponent;

/** Pick fruit from any IRRPickable in reach into the owner's basket (P2 interact). */
UCLASS(ClassGroup = (RipeRun), meta = (BlueprintSpawnableComponent))
class RIPERUN_API URRPickerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URRPickerComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float PickReach = 230.0f;
	/** Height above the actor origin the reach is measured from (hands, not feet). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HandHeight = 40.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FocusScanInterval = 0.1f;

	/** Pick the nearest fruit in reach into the basket (preferred slot = selected). */
	bool TryPick();
	bool HasFocus() const { return FocusActor.IsValid(); }
	FVector GetFocusLocation() const { return FocusLocation; }
	AActor* GetFocusActor() const { return FocusActor.Get(); }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool FindNearest(AActor*& OutActor, int32& OutSpot, FVector& OutLocation) const;
	URRBasketComponent* Basket() const;

	TWeakObjectPtr<AActor> FocusActor;
	int32 FocusSpot = INDEX_NONE;
	FVector FocusLocation = FVector::ZeroVector;
	float ScanClock = 0.0f;
};
