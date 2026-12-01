// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Data/RRBasketSim.h"
#include "RRMatchConfig.generated.h"

class UDataTable;

/** Every match number and content table (Pillar 5 + data-driven gameplay). Tuning means editing this asset. */
UCLASS(BlueprintType)
class RIPERUN_API URRMatchConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Tide length (upgrade 3: 8 islands, a clean autoplay run takes 49-71 s (north is slower) -> 75 s + 8 golden). Provisional (C8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float RoundSeconds = 75.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 CountdownSeconds = 3;
	/** Lives (upgrade 3, user: "there are not fixed number of hits that can be taken"): every hit and every sea fall costs one. Provisional (C8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 MaxSeaFalls = 5;
	/** After a hit, further hits for this long cost nothing (a cannon volley or a crab double-pinch is one hit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HitGraceSeconds = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float RespawnDelay = 1.0f;
	/** Feet below this height count as in the sea. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SeaFallZ = -40.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float KillZ = -2000.0f;
	/** The final seconds where the timer turns danger and the music speeds up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float LowTimeSeconds = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MusicRushSeconds = 20.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MusicRushPitch = 1.12f;
	/** Seconds after Victory / Defeat before autoplay restarts the round. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float AutoplayRestartDelay = 4.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 BasketSlots = 4;
	/** Rising tide: the sea climbs this far (cm) as the clock runs out (time bonuses lower it again). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tide") float TideRise = 90.0f;
	// ---- Pirate ship cannon fire (upgrade 2). Provisional (C8). ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") bool bCannonsEnabled = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") FVector ShipLocation = FVector(7600.0f, 3700.0f, -40.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float ShipYaw = 0.0f;
	/** First island index the ship fires at (0 = landing beach stays a safe tutorial). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") int32 CannonFirstIsland = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonFirstDelay = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonInterval = 3.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonRetrySeconds = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonWarnSeconds = 1.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonRadius = 230.0f;
	/** Aim: where the target will be in this many seconds, plus a random spread (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonLead = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonSpread = 120.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonArcHeight = 1400.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonKnockback = 700.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonKnockUp = 380.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonStun = 0.7f;
	/** A pawn this far above the impact (mid-leap) is not hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonHitHeight = 120.0f;
	/** Only broad land is shelled: the target and the player need solid ground this far around them, this high above the tide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonLandCheckRadius = 260.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonLandMinHeight = 60.0f;
	/** ...and nearly flat (every probe within this of the centre height), so the flat warning ring lies on the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonFlatTolerance = 70.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cannon") float CannonQuietAfterEat = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FRRRipenTuning Ripen;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content") TObjectPtr<UDataTable> FruitPowers;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content") TObjectPtr<UDataTable> Islands;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content") TObjectPtr<UDataTable> Placements;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content") TObjectPtr<UDataTable> BotRoute;

	/** Feedback assets are looked up by name under these roots (S_RR_<Cue>, NS_RR_<Name>). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content") FString SoundRoot = TEXT("/Game/RipeRun/Audio");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content") FString VfxRoot = TEXT("/Game/RipeRun/VFX");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content") FString MeshRoot = TEXT("/Game/RipeRun/Meshes");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content") FString MaterialRoot = TEXT("/Game/RipeRun/Materials");

	static const URRMatchConfig* Get(const UObject* WorldContext);
};
