// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RRIceStrip.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

/** A walkable strip of sea ice frozen ahead of the pirate (frost power). Grows out fast, then melts and sinks. */
UCLASS()
class RIPERUN_API ARRIceStrip : public AActor
{
	GENERATED_BODY()

public:
	ARRIceStrip();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<UBoxComponent> Floor;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Visual;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HalfWidth = 120.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HalfThickness = 18.0f;
	/** Seconds to freeze out to full length. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float GrowSeconds = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MeltSeconds = 1.0f;
	/** Extra height above the sea surface so wave crests never cut through the ice (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SeaClearance = 10.0f;
	/** Mesh length in cm at scale 1 (SM_RR_Ice spans X 0..100). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MeshLength = 100.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MeshWidth = 240.0f;

	void Init(float InLength, float InSeconds);
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void Apply(float Alpha, float Sink);
	float Length = 1000.0f;
	float Life = 6.0f;
	float Age = 0.0f;
	FVector Start = FVector::ZeroVector;
	/** Tide height when the strip formed: the strip floats up with the rising tide so the sea never pokes through it. */
	float SpawnTideZ = 0.0f;
	float CurrentTideZ() const;
	FVector Forward = FVector::ForwardVector;
};
