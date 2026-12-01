// Copyright Ripe Run. All Rights Reserved.

#include "Components/RRPickerComponent.h"
#include "Components/RRBasketComponent.h"
#include "Framework/RREventSubsystem.h"
#include "Interfaces/RRInterfaces.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Actor.h"
#include "RipeRun.h"

#define LOCTEXT_NAMESPACE "RipeRun"

URRPickerComponent::URRPickerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

URRBasketComponent* URRPickerComponent::Basket() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<URRBasketComponent>() : nullptr;
}

bool URRPickerComponent::FindNearest(AActor*& OutActor, int32& OutSpot, FVector& OutLocation) const
{
	OutActor = nullptr;
	OutSpot = INDEX_NONE;
	const AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return false;
	}
	const FVector Hand = Owner->GetActorLocation() + FVector(0.0f, 0.0f, HandHeight);
	TArray<AActor*> Trees;
	UGameplayStatics::GetAllActorsWithTag(World, TEXT("RR.Tree"), Trees);
	float BestDist = TNumericLimits<float>::Max();
	for (AActor* A : Trees)
	{
		const IRRPickable* P = Cast<IRRPickable>(A);
		int32 Spot = INDEX_NONE;
		FVector Loc;
		if (P && FVector::Dist(A->GetActorLocation(), Hand) < PickReach + 600.0f && P->RR_FindFruit(Hand, PickReach, Spot, Loc))
		{
			const float D = FVector::Dist(Hand, Loc);
			if (D < BestDist)
			{
				BestDist = D;
				OutActor = A;
				OutSpot = Spot;
				OutLocation = Loc;
			}
		}
	}
	return OutActor != nullptr;
}

bool URRPickerComponent::TryPick()
{
	URRBasketComponent* B = Basket();
	AActor* Target = nullptr;
	int32 Spot = INDEX_NONE;
	FVector Loc;
	if (!B || !FindNearest(Target, Spot, Loc))
	{
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Pick: nothing in reach of %s"), GetOwner() ? *GetOwner()->GetActorLocation().ToString() : TEXT("?"));
		return false;
	}
	URREventSubsystem* E = URREventSubsystem::Get(this);
	if (B->IsFull())
	{
		if (E)
		{
			E->OnNotice.Broadcast(LOCTEXT("BasketFull", "BASKET FULL  \u00B7  F EAT OR Q TOSS"), true);
		}
		return false;
	}
	IRRPickable* P = Cast<IRRPickable>(Target);
	ERRFruitType Type = ERRFruitType::None;
	float Ripeness = 0.0f;
	if (!P || !P->RR_TakeFruit(Spot, Type, Ripeness))
	{
		return false;
	}
	const int32 Slot = B->Add(Type, Ripeness, B->GetSelected());
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Picked %s %.2f into slot %d"), *RRFruit::TypeName(Type).ToString(), Ripeness, Slot + 1);
	if (E)
	{
		E->OnPicked.Broadcast(Type, Ripeness, Slot, Loc);
		if (Ripeness >= B->GetTuning().OverripeThreshold && Type != ERRFruitType::Golden)
		{
			E->PromptOnce(TEXT("FirstOverripe"), LOCTEXT("PromptOverripe", "OVERRIPE  \u00B7  Q  TOSS IT"), GetOwner()->GetActorLocation() + FVector(0, 0, 140), true);
		}
		E->PromptOnce(TEXT("FirstSlot"), LOCTEXT("PromptSlot", "1-4  CHOOSE THE SLOT  \u00B7  RIPE FRUIT RIPENS ITS NEIGHBOURS"), GetOwner()->GetActorLocation() + FVector(0, 0, 140));
	}
	FocusActor.Reset();
	return true;
}

void URRPickerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ScanClock -= DeltaTime;
	if (ScanClock > 0.0f)
	{
		return;
	}
	ScanClock = FocusScanInterval;
	AActor* A = nullptr;
	int32 Spot = INDEX_NONE;
	FVector Loc;
	if (FindNearest(A, Spot, Loc))
	{
		FocusActor = A;
		FocusSpot = Spot;
		FocusLocation = Loc;
		if (URREventSubsystem* E = URREventSubsystem::Get(this))
		{
			const IRRPickable* P = Cast<IRRPickable>(A);
			if (P && P->RR_FruitType() == ERRFruitType::Golden)
			{
				E->PromptOnce(TEXT("FirstGolden"), LOCTEXT("PromptGolden", "GOLDEN  \u00B7  RIPENS ITS NEIGHBOURS FAST  \u00B7  EAT FOR +8 S"), Loc + FVector(0, 0, 40));
			}
			else
			{
				E->PromptOnce(TEXT("FirstPick"), LOCTEXT("PromptPick", "E  PICK"), Loc + FVector(0, 0, 40));
			}
		}
	}
	else
	{
		FocusActor.Reset();
		FocusSpot = INDEX_NONE;
	}
}

#undef LOCTEXT_NAMESPACE
