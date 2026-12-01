// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Data/RRTypes.h"
#include "RRPowerComponent.generated.h"

class ACharacter;
class UCharacterMovementComponent;

/**
 * Fruit powers and backfires (new system N2). Eat(type, band) looks up the "<Type>_<Band>" row and applies its
 * movement deltas to the owning character's movement component, restoring the cached defaults on expiry.
 * Works on any ACharacter. One power at a time: a new eat replaces the running one.
 */
UCLASS(ClassGroup = (RipeRun), meta = (BlueprintSpawnableComponent))
class RIPERUN_API URRPowerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URRPowerComponent();

	/** Spawned for frost rows (defaults to ARRIceStrip). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") TSubclassOf<class ARRIceStrip> IceStripClass;
	/** The strip starts this far behind the eater, at the water surface. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StripBackOffset = 120.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StripSurfaceZ = 4.0f;
	/** Lift backfire drifts along this world direction (downwind, off the route). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FVector WindDirection = FVector(0.25f, 1.0f, 0.0f);
	/** Glide: how fast the horizontal speed is pulled to GlideForward. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float GlideSteer = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float GlideAirControl = 0.9f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float LiftGravityScale = 0.25f;

	/** Start the power for this fruit. Returns the row used (nullptr when the table has no row). */
	const FRRFruitPowerRow* Eat(ERRFruitType Type, ERRRipeBand Band);
	void Cancel();

	bool IsActive() const { return bActive; }
	ERRFruitType GetType() const { return bActive ? Row.Type : ERRFruitType::None; }
	ERRRipeBand GetBand() const { return Row.Band; }
	float GetTimeLeft() const { return bActive ? TimeLeft : 0.0f; }
	float GetDuration() const { return bActive ? Row.Duration : 0.0f; }
	bool IsFrozen() const { return bActive && Row.bFreeze; }
	bool IsGliding() const { return bGliding; }
	float GetJumpMul() const { return bActive ? Row.JumpMul : 1.0f; }
	float GetSpeedMul() const { return bActive ? Row.SpeedMul : 1.0f; }
	/** Aimed leap: horizontal launch speed (cm/s) added on jump while this power is active (0 = a normal jump). */
	float GetLeapForward() const { return bActive ? Row.LeapForward : 0.0f; }
	float GetGravityScale() const { return (bActive && Row.LiftZ > 0.0f) ? LiftGravityScale : (bCached ? BaseGravity : 1.0f); }
	bool BlocksJump() const { return bActive && Row.bNoJump; }
	float ControlScale() const { return bActive ? Row.ControlScale : 1.0f; }
	int32 SmashHits() const { return bActive ? Row.SmashHits : 0; }
	bool IsDrifting() const { return bActive && Row.DriftSpeed > 0.0f; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	ACharacter* Char() const;
	UCharacterMovementComponent* Move() const;
	void Restore();

	FRRFruitPowerRow Row;
	bool bActive = false;
	bool bGliding = false;
	float TimeLeft = 0.0f;
	float BounceClock = 0.0f;
	bool bCached = false;
	float BaseJumpZ = 0.0f;
	float BaseWalkSpeed = 0.0f;
	float BaseGravity = 1.0f;
	float BaseAirControl = 0.0f;
};
