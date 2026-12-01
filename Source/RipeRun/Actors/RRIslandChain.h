// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/RRInterfaces.h"
#include "Data/RRTypes.h"
#include "RRIslandChain.generated.h"

class UStaticMeshComponent;
class ARRFruitTree;
class ARRBarricade;
class ARRTreasureChest;

/**
 * Builds the island chain from the config's data tables at BeginPlay (P40): the sea, the island meshes, props,
 * fruit trees, shore signs, the barricade and the chest. Re-running the level rebuilds it from data, so layout
 * changes need no editor work. Answers progress / checkpoint queries for the GameMode and the bot (IRRCourse).
 */
UCLASS()
class RIPERUN_API ARRIslandChain : public AActor, public IRRCourse
{
	GENERATED_BODY()

public:
	ARRIslandChain();

	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Sea;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SeaSize = 60000.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SeaZ = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") TSubclassOf<ARRFruitTree> TreeClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") TSubclassOf<ARRBarricade> BarricadeClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") TSubclassOf<ARRTreasureChest> ChestClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") TSoftObjectPtr<UStaticMesh> TreeMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float TreeScale = 1.5f;
	/** Signs: the crate sits on the post at this height; the fruit inside is shown at this scale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SignPostHeight = 150.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SignFruitScale = 1.6f;
	virtual int32 RR_TotalCoins() const override { return TotalCoins; }

	// IRRCourse
	virtual int32 RR_IslandAt(const FVector& Location) const override;
	virtual FVector RR_Checkpoint(int32 Island) const override;
	virtual int32 RR_NumIslands() const override { return Islands.Num(); }
	virtual void Tick(float DeltaSeconds) override;
	virtual FText RR_IslandGoal(int32 Island) const override { return Islands.IsValidIndex(Island) ? Islands[Island].Goal : FText::GetEmpty(); }
	virtual FVector RR_ChestLocation() const override { return ChestLocation; }

protected:
	virtual void BeginPlay() override;

private:
	void BuildIslands();
	void BuildPlacements();
	bool GroundAt(const FVector& XY, FVector& Out) const;
	UStaticMeshComponent* AddMesh(UStaticMesh* Mesh, UMaterialInterface* Mat, const FTransform& Xf, bool bCollide);

	TArray<FRRIslandRow> Islands;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> IslandMeshes;
	FVector ChestLocation = FVector::ZeroVector;
	int32 TotalCoins = 0;
	bool bShipWarmedUp = false;
	static FVector ParseVec(const FString& S);
};
