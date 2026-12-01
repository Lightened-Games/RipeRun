// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Data/RRTypes.h"
#include "RRThrownFruit.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class ARRSplat;

/** A tossed fruit: flies on a ballistic arc, splats on sand (drawing gulls) or plops into the sea. */
UCLASS()
class RIPERUN_API ARRThrownFruit : public AActor
{
	GENERATED_BODY()

public:
	ARRThrownFruit();

	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Visual;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UProjectileMovementComponent> Projectile;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") TSubclassOf<ARRSplat> SplatClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SeaZ = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MaxLife = 5.0f;

	void Launch(ERRFruitType InType, float InRipeness, const FVector& Velocity);
	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION() void HandleStop(const FHitResult& Hit);
	void Finish(const FVector& Where, bool bOnLand);

	ERRFruitType Type = ERRFruitType::Spring;
	float Ripeness = 0.9f;
	float Age = 0.0f;
	bool bDone = false;
};
