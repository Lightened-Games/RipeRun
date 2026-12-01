// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/RRInterfaces.h"
#include "RRTreasureChest.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;

/** The buried treasure (CC0 Poly Haven chest) with a gold ring and a bobbing chevron. Touch it to dig it up. */
UCLASS()
class RIPERUN_API ARRTreasureChest : public AActor, public IRRDiggable
{
	GENERATED_BODY()

public:
	ARRTreasureChest();

	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<USphereComponent> Trigger;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Chest;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Mound;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Chevron;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DigSeconds = 1.2f;
	/** How deep the chest starts in the sand and how high it rises when dug. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float BuriedDepth = 34.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ChevronHeight = 260.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ChevronBob = 18.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ChestScale = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float GlowIntensity = 60.0f;

	// IRRDiggable
	virtual bool RR_CanDig() const override { return !bDug; }
	virtual float RR_Dig(AActor* Digger) override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION() void HandleOverlap(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);

	bool bDug = false;
	float DigAge = -1.0f;
	float Clock = 0.0f;
	FVector ChestRest = FVector::ZeroVector;
};
