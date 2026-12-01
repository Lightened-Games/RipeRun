// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/RRInterfaces.h"
#include "RRBarricade.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

/** A plank-and-crate palisade across a sand neck. Iron-heavy contact deals hits; at 0 HP the pieces fly apart. */
UCLASS()
class RIPERUN_API ARRBarricade : public AActor, public IRRSmashable
{
	GENERATED_BODY()

public:
	ARRBarricade();

	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UBoxComponent> Blocker;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 HitPoints = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FVector HalfExtent = FVector(40.0f, 230.0f, 150.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 Planks = 7;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float BreakImpulse = 650.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CrackDegrees = 9.0f;
	/** Broken planks fly out to the sides (not onto the path), then shrink away so legs never pass through them. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SideThrow = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DebrisHoldSeconds = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DebrisShrinkSeconds = 0.35f;

	virtual void Tick(float DeltaSeconds) override;

	// IRRSmashable
	virtual bool RR_Smash(int32 Hits, AActor* By, const FVector& Direction) override;
	virtual bool RR_IsBroken() const override { return HitPoints <= 0; }

protected:
	virtual void BeginPlay() override;

private:
	void Build();
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
	TArray<FVector> PieceScales;
	float DebrisAge = -1.0f;
};
