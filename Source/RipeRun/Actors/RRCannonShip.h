// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Data/RRTypes.h"
#include "Interfaces/RRInterfaces.h"
#include "RRCannonShip.generated.h"

class UStaticMeshComponent;

/** One shot: a warning ring on the ground, a ball arcing in from the ship, an impact that knocks back. */
USTRUCT()
struct FRRCannonShot
{
	GENERATED_BODY()

	FVector From = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;
	float Age = 0.0f;
	float TrailClock = 0.0f;
	bool bWhistled = false;
	FRotator Spin = FRotator::ZeroRotator;
	/** The warning, projected onto the ground (no clipping on slopes): an outer ring and a fill that grows toward it. */
	UPROPERTY() TObjectPtr<class UDecalComponent> Decal;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> DecalMID;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ball;
};

/** One smoke, dust or fire puff: a soft translucent sphere that grows, drifts and fades. */
USTRUCT()
struct FRRCannonPuff
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> MID;
	FVector Velocity = FVector::ZeroVector;
	float Age = 0.0f;
	float Life = 1.0f;
	float R0 = 50.0f;
	float R1 = 200.0f;
	float Peak = 0.6f;
};

/** A short-lived flash light (muzzle or impact) that fades out. */
USTRUCT()
struct FRRCannonFlash
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<class UPointLightComponent> Light;
	float Age = 0.0f;
	float Life = 0.2f;
	float Peak = 0.0f;
};

/**
 * A pirate ship offshore that shells the route (upgrade 2026-11-09, reviewer: "no consequences/difficulty").
 * Every CannonInterval it aims at where the player will be, shows a red ring for CannonWarnSeconds, then the ball
 * lands: splash or dust, a camera shake for everyone near, knockback (often into the sea) for whoever is inside.
 * It only fires at broad land (never necks, beaches, the ice or a run-up) and holds fire right after an eat.
 * All numbers live in URRMatchConfig (Cannon*). Exposes its live rings to the bot through IRRDangerSource.
 */
UCLASS()
class RIPERUN_API ARRCannonShip : public AActor, public IRRDangerSource
{
	GENERATED_BODY()

public:
	ARRCannonShip();
	virtual void Tick(float DeltaSeconds) override;
	virtual void RR_GetDangers(TArray<FVector4>& Out) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Hull;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assets") TSoftObjectPtr<UStaticMesh> HullMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HullScale = 1.6f;
	/** Muzzle relative to the hull (cm, unscaled ship space). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FVector MuzzleOffset = FVector(0.0f, 0.0f, 450.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float BobAmplitude = 22.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float BobSpeed = 0.7f;
	/** Upgrade 3: three ships, each covering a stretch of the route (island indices, inclusive) and firing a volley. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 MinIsland = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 MaxIsland = 6;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 Volley = 1;
	/** Extra balls in a volley land at least this far from the others (cm). */
	/** Warning decal projection depth (cm, half): reaches slopes above and below the impact point. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DecalDepth = 250.0f;
	UPROPERTY(Transient) TObjectPtr<class UDecalComponent> WarmupDecal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float VolleySpacing = 520.0f; // > 2 x ring radius: volley rings never overlap (user 2026-11-16)
	/** Only the ship that does the warm-up registers the hidden meshes (the first one spawned). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") bool bWarmup = true;

	// ---- Shot presentation (upgrade 2b). Provisional (C8).
	/** The muzzle sits on the hull side facing the target: this far out from the hull centre (cm, world). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float MuzzleSideOut = 260.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float MuzzleHeight = 260.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float BallScale = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float BallSpinDegPerSec = 540.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float TrailInterval = 0.04f;
	/** Trail puff radius: start, end (cm) and life (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") FVector TrailPuff = FVector(35.0f, 120.0f, 1.0f);
	/** Smoke puffs at the muzzle and the impact: count, start radius, end radius, life. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") int32 MuzzleSmokePuffs = 6;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") FVector MuzzleSmoke = FVector(60.0f, 240.0f, 2.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") int32 ImpactSmokePuffs = 9;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") FVector ImpactSmoke = FVector(70.0f, 260.0f, 2.2f);
	/** Sand thrown up at the impact (same puff, sand colour). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") int32 ImpactSandPuffs = 4;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") FVector ImpactSand = FVector(50.0f, 150.0f, 0.9f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") FLinearColor SandColor = FLinearColor(0.62f, 0.5f, 0.34f);
	/** Fire core at the muzzle and the impact: start radius, end radius, life. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") FVector FireBall = FVector(50.0f, 190.0f, 0.3f);
	/** Peak opacity of smoke and fire puffs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float SmokeOpacity = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float FireOpacity = 0.85f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float PuffSpeed = 380.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float PuffDrag = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float PuffRise = 140.0f;
	/** Flash lights: warm orange, short. Intensity in candelas; short enough to keep exposure sane at EV100 8. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") FLinearColor FlashColor = FLinearColor(1.0f, 0.55f, 0.2f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float MuzzleFlashIntensity = 3000.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float ImpactFlashIntensity = 450.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float FlashRadius = 900.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float FlashSeconds = 0.18f;
	/** The hull rolls away from the shot, then settles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float RecoilDegrees = 4.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float RecoilSettle = 3.0f;
	/** The whistle starts this long before impact. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Shot") float WhistleLead = 1.0f;

protected:
	virtual void BeginPlay() override;

private:
	bool PickTarget(const APawn* Pawn, FVector& OutTarget) const;
	bool IsBroadLand(const FVector& Point, float TideZ) const;
	void Fire(const FVector& Target);
	void Impact(const FRRCannonShot& Shot);
	UFUNCTION() void HandleEaten(ERRFruitType Type, ERRRipeBand Band, FVector Location, float Duration);

	void Flash(const FVector& Where, float Intensity);
	/** Size = (start radius, end radius, life). Fire uses the glowing material; Tint overrides the smoke colour. */
	void Puff(const FVector& Where, const FVector& Velocity, const FVector& Size, bool bFire, const FLinearColor* Tint = nullptr);
	void Burst(const FVector& Where, const FVector& Dir, int32 Count, const FVector& Size, float Spread, const FLinearColor* Tint = nullptr);
	void TickPuffs(float DeltaSeconds);

	UPROPERTY() TArray<FRRCannonShot> Shots;
	UPROPERTY() TArray<FRRCannonPuff> Puffs;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Warmups;
	/** Warm-up components live this long (s), then go. */
	float WarmupSeconds = 4.0f;
	UPROPERTY() TArray<FRRCannonFlash> Flashes;
	float Recoil = 0.0f;
	float RecoilSign = 1.0f;
	float Clock = 0.0f;
	float QuietLeft = 0.0f;
	float Time = 0.0f;
	int32 Volleys = 0;
	FVector BaseLocation = FVector::ZeroVector;
};
