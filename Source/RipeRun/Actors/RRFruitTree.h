// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/RRInterfaces.h"
#include "RRFruitTree.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class USphereComponent;
class UCapsuleComponent;
class UMaterialInstanceDynamic;

USTRUCT()
struct FRRFruitSpot
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Fruit;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Stem;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MID;
	FVector Rest = FVector::ZeroVector;
	float Ripeness = 0.0f;
	bool bHanging = true;
	float RegrowLeft = 0.0f;
	float Phase = 0.0f;
};

/**
 * A fruit tree (CC0 Poly Haven tree + our generated fruit): 2-4 spots that ripen slowly on the branch.
 * A picked spot stays bare for TreeRegrowSeconds (longer than the round can use). Golden fruit uses the same
 * actor with no tree mesh, sitting on a small mound.
 */
UCLASS()
class RIPERUN_API ARRFruitTree : public AActor, public IRRPickable
{
	GENERATED_BODY()

public:
	ARRFruitTree();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> TreeMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<UCapsuleComponent> Trunk;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<USphereComponent> PickVolume;
	/** Blocks only the CameraCanopy trace, so the player camera stays out of the leaves. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<class UBoxComponent> CanopyBlock;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SpotRadius = 105.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SpotHeight = 225.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SpotHeightJitter = 22.0f;
	/** Trees are scaled wider than tall (Z = scale * this): a broad canopy over the fruit without lifting it out of reach. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float TreeHeightRatio = 0.85f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float GoldenHeight = 70.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float TreeRegrowSeconds = 45.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float RegrowRipeness = 0.05f;
	/** Green fruit hangs smaller; ripe and overripe are full size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float GreenScale = 0.72f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FruitScale = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SwayDegrees = 6.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StemLength = 70.0f;
	/** Stems grow up to the first branch or leaf above the fruit (traced into the tree mesh), so fruit hangs from the tree. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MaxStemLength = 420.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StemEmbed = 35.0f;
	/** Where the canopy starts, as a fraction of the tree mesh height (the visual mesh has no collision to trace). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CanopyStartFraction = 0.5f;
	/** Canopy camera blocker: share of the tree footprint it covers (XY). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CanopyBlockXY = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float PickTweenSeconds = 0.3f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float PickTweenRise = 45.0f;

	/** Called by the island builder before BeginPlay finishes building the spots. */
	void Setup(ERRFruitType InType, const TArray<float>& InSpots, UStaticMesh* InTree, float InTreeScale);

	// IRRPickable
	virtual bool RR_FindFruit(const FVector& From, float Reach, int32& OutSpot, FVector& OutLocation) const override;
	virtual bool RR_TakeFruit(int32 Spot, ERRFruitType& OutType, float& OutRipeness) override;
	virtual ERRFruitType RR_FruitType() const override { return Type; }
	virtual float RR_SpotRipeness(int32 Spot) const override;
	virtual int32 RR_NumSpots() const override { return Spots.Num(); }
	virtual FVector RR_SpotLocation(int32 Spot) const override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void BuildSpots();
	void RefreshSpot(FRRFruitSpot& S);

	ERRFruitType Type = ERRFruitType::Spring;
	TArray<float> StartRipeness;
	UPROPERTY() TArray<FRRFruitSpot> Spots;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Tween;
	float TweenAge = -1.0f;
	FVector TweenFrom = FVector::ZeroVector;
	FVector TweenScale = FVector(1.0f);
	float Clock = 0.0f;
	bool bBuilt = false;
};
