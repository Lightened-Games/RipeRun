// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Data/RRTypes.h"
#include "RRGameFeelComponent.generated.h"

class UAudioComponent;

/**
 * Game feel (P20): listens to the event bus and answers every event with sound, VFX, camera shake and hit-stop.
 * Owns the music and ambience loops. Attach to the player pawn (or any actor with a local controller nearby).
 */
UCLASS(ClassGroup = (RipeRun), meta = (BlueprintSpawnableComponent))
class RIPERUN_API URRGameFeelComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URRGameFeelComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HitStopSeconds = 0.05f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HitStopDilation = 0.05f;
	/** Landing speed (cm/s) that gives a full-strength landing shake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HardLandingSpeed = 1100.0f;
	/** Cannon impacts shake the camera within this range (cm) beyond the blast radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CannonShakeRange = 1800.0f;
	/** Landings at least this hard (0-1 of the hard-landing range) also get the 50 ms hit-stop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float HitStopLandingAlpha = 0.9f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MinLandingShakeSpeed = 380.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MusicVolume = 0.42f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float AmbienceVolume = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FootstepVolume = 0.25f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Shake(bool bImpact, float Scale);
	void HitStop();

	UFUNCTION() void HandleMatchState(ERRMatchState State, ERRDefeatReason Reason);
	UFUNCTION() void HandleCountdown(int32 SecondsLeft);
	UFUNCTION() void HandleJumped(FVector Location, float Strength);
	UFUNCTION() void HandleLanded(FVector Location, float Speed);
	UFUNCTION() void HandleCannon(FVector Location, float Radius);
	UFUNCTION() void HandleFootstep(FVector Location, float Strength);
	UFUNCTION() void HandlePicked(ERRFruitType Type, float Ripeness, int32 Slot, FVector Location);
	UFUNCTION() void HandleBand(int32 Slot, ERRFruitType Type, ERRRipeBand Band);
	UFUNCTION() void HandleSelected(int32 Slot);
	UFUNCTION() void HandleEaten(ERRFruitType Type, ERRRipeBand Band, FVector Location, float Duration);
	UFUNCTION() void HandleTossed(FVector Location, float Strength);
	UFUNCTION() void HandleSplat(ERRFruitType Type, FVector Location, AActor* Splat);
	UFUNCTION() void HandleGullTelegraph(FVector Location, float Strength);
	UFUNCTION() void HandleGullDive(FVector Location, float Strength);
	UFUNCTION() void HandlePlayerHit(FVector Location, float Strength);
	UFUNCTION() void HandleSeaFall(int32 Falls, FVector Location);
	UFUNCTION() void HandleIce(FVector Location, float Length);
	UFUNCTION() void HandleFrozen(FVector Location, float Seconds);
	UFUNCTION() void HandleBarricade(FVector Location, bool bBroken);
	UFUNCTION() void HandleDig(FVector Location, float Seconds);
	UFUNCTION() void HandleTreasure(FVector Location, float Strength);
	UFUNCTION() void HandleTimeBonus(float Seconds, FVector Location);
	UFUNCTION() void HandleIsland(int32 Island, int32 Total);

	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Ambience;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> GlideLoop;
	FTimerHandle HitStopTimer;
	bool bRush = false;
};
