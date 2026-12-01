// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/RRInterfaces.h"
#include "RRHazards.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Upgrade 3 (reviewer round 3: "more complexity, more islands, more paths"): the island hazards and pickups.
 * Every one is spawned by ARRIslandChain from DT_RR_Placements and talks to the pirate only through IRRKnockable,
 * to the match through IRRMatchInfo and to the bot through IRRJumpHazard. All numbers are Tuning UPROPERTYs
 * (provisional until the user confirms them, C8).
 */
namespace RRHazard
{
	APawn* Player(const UObject* Ctx);
	float TideZ(const UObject* Ctx);
	bool IsActive(const UObject* Ctx);
	/** Feet of the player (capsule bottom). */
	FVector Feet(const APawn* P);
	UStaticMeshComponent* AddPart(AActor* Owner, USceneComponent* Parent, FName Mesh, FName Material, bool bCollide = false);
	/** Uniform scale that makes the mesh's largest horizontal size equal Size (cm). */
	float FitScale(const UStaticMeshComponent* C, float Size);
	/** Sea swell height (cm) at a world point now: the same two swells the sea material (M_RR_Sea) moves its surface by,
	 * so floating things ride the visible waves (reviewer 2026-11-21: "the water looks static, make it move with waves"). */
	float WaveZ(const UObject* Ctx, float X, float Y);
}

/** Buried snap trap: steel jaws on the sand. Step in and you are held (a lost second, an easy cannon target). Jump over. */
UCLASS()
class RIPERUN_API ARRSnapTrap : public AActor, public IRRJumpHazard
{
	GENERATED_BODY()
public:
	ARRSnapTrap();
	virtual void Tick(float DeltaSeconds) override;
	virtual void RR_GetJumpHazards(TArray<FVector4>& Out) const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float TriggerRadius = 62.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HoldSeconds = 1.1f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float RearmSeconds = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Size = 90.0f;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> JawA;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> JawB;
	float Closed = -1.0f;
	float Time = 0.0f;
};

/** A floating barrel stepping stone: bobs on the tide and starts to sink a moment after you land on it. */
UCLASS()
class RIPERUN_API ARRFloatBarrel : public AActor
{
	GENERATED_BODY()
public:
	ARRFloatBarrel();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Diameter = 150.0f; // ~28 cm clear water between barrels: they never touch while bobbing
	/** The barrel's top sits this far above the sea. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float TopAboveSea = 40.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SinkDelay = 0.7f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SinkSpeed = 90.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SinkDepth = 160.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ResetDelay = 1.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float RiseSpeed = 70.0f;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Barrel;
	float TopLocal = 0.0f;
	float Stand = 0.0f;
	float Away = 0.0f;
	float Sunk = 0.0f;
	float Time = 0.0f;
	bool bCreaked = false;
	// Reaction under the pirate (reviewer 2026-11-21: "let them bob or sink a little under him"): a damped dip on
	// landing, a little weight while standing, and a tilt toward the feet.
	float Dip = 0.0f;
	float DipVel = 0.0f;
	FVector2D Tilt = FVector2D::ZeroVector;
	bool bWasOn = false;
};

/** An old rope bridge: each plank drops a moment after you step on it, and comes back a few seconds later. */
UCLASS()
class RIPERUN_API ARRRopeBridge : public AActor
{
	GENERATED_BODY()
public:
	ARRRopeBridge();
	virtual void Tick(float DeltaSeconds) override;
	void Setup(const FVector& InEnd);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float PlankPitch = 72.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float DropDelay = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float RespawnSeconds = 5.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HalfWidth = 100.0f;

private:
	struct FPlank
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FVector Rest = FVector::ZeroVector;
		float Clock = -1.0f; // -1 resting, >= 0 since stepped on
		float Fall = 0.0f;
		bool bGone = false;
		float A = 0.0f;   // 0..1 along the span
		float Jit = 0.0f; // resting roll jitter
	};
	TArray<FPlank> Planks;
	// Sway (reviewer 2026-11-21: "let the bridge sway when he runs on it").
	TArray<TObjectPtr<UStaticMeshComponent>> Ropes;
	TArray<FVector> RopeRest;
	FVector BStart = FVector::ZeroVector;
	float BLen = 1.0f;
	float Sway = 0.0f;
	float SwayT = 0.0f;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	FRotator Yaw = FRotator::ZeroRotator;
};

/** A blowhole: bubbles, a warning hiss, then a water spout that throws whoever stands on it high into the air. */
UCLASS()
class RIPERUN_API ARRGeyser : public AActor
{
	GENERATED_BODY()
public:
	ARRGeyser();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float LaunchSpeed = 1250.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float LaunchRadius = 110.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float IdleSeconds = 1.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float WarnSeconds = 0.7f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float BurstSeconds = 0.9f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SpoutHeight = 520.0f;
	/** Reads as a launcher (reviewer 2026-11-21): a bubbling spray column at rest and gold arrows rising out of it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float IdleSpoutHeight = 130.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ArrowRise = 260.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ArrowSize = 70.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float PromptDistance = 750.0f;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Spout;
	UPROPERTY() TArray<TObjectPtr<class UNiagaraComponent>> Fountains;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SpoutMID;
	float Clock = 0.0f;
	float FxClock = 0.0f;
	bool bLaunched = false;
	bool bHissed = false;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Arrows;
	float ArrowScale = 1.0f;
	float Age = 0.0f;
};

/** A beach crab walking sideways between two points. It pinches (knockback) on contact; jump on it to flip it for a doubloon. */
UCLASS()
class RIPERUN_API ARRCrab : public AActor, public IRRJumpHazard
{
	GENERATED_BODY()
public:
	ARRCrab();
	virtual void Tick(float DeltaSeconds) override;
	virtual void RR_GetJumpHazards(TArray<FVector4>& Out) const override;
	void Setup(const FVector& InEnd);
	bool IsAlive() const { return !bFlipped; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Speed = 150.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float EndPause = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ContactRadius = 78.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StompRadius = 95.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Knockback = 500.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float KnockUp = 320.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Stun = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StompBounce = 650.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Size = 95.0f;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	/** Solid shell: the pirate bumps into or lands on the crab instead of walking through it. */
	UPROPERTY() TObjectPtr<class UBoxComponent> Shell;
	FVector A = FVector::ZeroVector;
	FVector B = FVector::ZeroVector;
	float T = 0.0f;
	float Dir = 1.0f;
	float Pause = 0.0f;
	float Cooldown = 0.0f;
	float Time = 0.0f;
	float FlipClock = -1.0f;
	bool bFlipped = false;
};

/** Barrels rolling down a slope at intervals: jump them or be knocked back down. */
UCLASS()
class RIPERUN_API ARRBarrelRoller : public AActor, public IRRJumpHazard
{
	GENERATED_BODY()
public:
	ARRBarrelRoller();
	virtual void Tick(float DeltaSeconds) override;
	virtual void RR_GetJumpHazards(TArray<FVector4>& Out) const override;
	void Setup(const FVector& InEnd);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Interval = 3.8f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Speed = 340.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Diameter = 95.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float LaneHalfWidth = 140.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Knockback = 520.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float KnockUp = 350.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Stun = 0.5f;
	/** Only rolls while the player is this close (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float WakeDistance = 2600.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 PoolSize = 4;

private:
	struct FRoll
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		float Dist = 0.0f;
		float Lane = 0.0f;
		float Spin = 0.0f;
		float SoundClock = 0.0f;
		bool bLive = false;
		FVector Centre = FVector::ZeroVector;
		// Off the shore into the sea with a splash, float a moment, then sink (reviewer 2026-11-21: "the drums
		// disappear suddenly, let them fall into the water with a splash").
		bool bInSea = false;
		float SeaClock = 0.0f;
	};
	TArray<FRoll> Rolls;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Meshes;
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	float Clock = 1.0f;
	float Cooldown = 0.0f;
	float Radius = 47.0f;
	float AxisOffset = 0.0f;
};

/** A spinning doubloon. Counts toward the star rating. */
UCLASS()
class RIPERUN_API ARRDoubloon : public AActor
{
	GENERATED_BODY()
public:
	ARRDoubloon();
	virtual void Tick(float DeltaSeconds) override;
	/** Coins over open water ride the rising tide. */
	bool bRideTide = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float PickupRadius = 105.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Size = 46.0f;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Coin;
	FVector Base = FVector::ZeroVector;
	float Time = 0.0f;
	float Taken = -1.0f;
};

/** Something afloat that rides the swell: driftwood, a loose barrel or crate, a far ship (reviewer 2026-11-21: "it feels
 * empty, add some things nearby and far off"). Visual only. */
UCLASS()
class RIPERUN_API ARRDrifter : public AActor
{
	GENERATED_BODY()
public:
	ARRDrifter();
	virtual void Tick(float DeltaSeconds) override;
	void Setup(UStaticMesh* Mesh, UMaterialInterface* Material, const FVector& Scale, float InAmp);

	/** How much of the swell it rides (ships less), and how much it tilts with the wave slope. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Amp = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float TiltScale = 1.0f;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	FVector Base = FVector::ZeroVector;
	float Yaw0 = 0.0f;
	float Phase = 0.0f;
};

/** A few gulls wheeling high over the islands: life in the sky, far from the route. Visual only. */
UCLASS()
class RIPERUN_API ARRFlock : public AActor
{
	GENERATED_BODY()
public:
	ARRFlock();
	virtual void Tick(float DeltaSeconds) override;
	void Setup(int32 Count, float InRadius, float InHeight);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float Speed = 420.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float GullScale = 1.4f;

private:
	struct FBird
	{
		TObjectPtr<UStaticMeshComponent> Body;
		TObjectPtr<UStaticMeshComponent> WingL;
		TObjectPtr<UStaticMeshComponent> WingR;
		float Phase = 0.0f;
		float RadiusMul = 1.0f;
		float Lift = 0.0f;
	};
	TArray<FBird> Birds;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	float Radius = 900.0f;
	float Height = 1200.0f;
	float Time = 0.0f;
};

