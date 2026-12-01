// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RRGull.generated.h"

class UStaticMeshComponent;

UENUM()
enum class ERRGullState : uint8
{
	Arrive,
	Circle,
	Telegraph,
	Dive,
	Climb
};

/**
 * A gull drawn to a splat (P9 simple agent + P27 telegraphed hazard). It circles the splat, picks anything tagged
 * RR.Diveable within DiveRadius, marks the spot with a danger ring and a cry, then dives at that marked spot.
 */
UCLASS()
class RIPERUN_API ARRGull : public AActor
{
	GENERATED_BODY()

public:
	ARRGull();

	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> WingL;
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> WingR;
	/** Dive warning projected onto the ground (no clipping on slopes). */
	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<class UDecalComponent> Ring;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float OrbitRadius = 330.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float OrbitHeight = 520.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float OrbitSpeedDeg = 55.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FlySpeed = 1000.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DiveRadius = 650.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DiveInterval = 3.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Telegraph = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DiveSpeed = 1700.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HitRadius = 120.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Knockback = 700.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float KnockUp = 380.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Stun = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FlapRate = 9.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FlapDegrees = 32.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float BodyScale = 1.0f;

	void Init(AActor* InSplat, int32 Index, int32 Count);
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	bool PickTarget(FVector& Out);
	void FlyTowards(const FVector& Goal, float Speed, float Dt);
	FVector OrbitPoint() const;

	TWeakObjectPtr<AActor> Splat;
	FVector Home = FVector::ZeroVector;
	ERRGullState State = ERRGullState::Arrive;
	float Angle = 0.0f;
	float Cooldown = 0.0f;
	float StateTime = 0.0f;
	float Clock = 0.0f;
	FVector DiveTarget = FVector::ZeroVector;
};
