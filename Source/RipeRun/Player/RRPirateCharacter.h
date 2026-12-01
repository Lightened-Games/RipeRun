// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Interfaces/RRInterfaces.h"
#include "RRPirateCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
class USkeletalMesh;
class UAnimSequence;
class UMaterialInterface;
class URRBasketComponent;
class URRPickerComponent;
class URRPowerComponent;
class URRGameFeelComponent;
class ARRThrownFruit;

/** A skinned piece (outfit, head, hair) that follows the hidden UAL driver rig. Empty material = keep the mesh's own. */
USTRUCT(BlueprintType)
struct FRRFollowerPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Outfit") TSoftObjectPtr<USkeletalMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Outfit") TArray<TSoftObjectPtr<UMaterialInterface>> Materials;
};

/**
 * The pirate: WASD on a fixed-yaw chase camera, Space jump, E pick, F eat, Q toss, 1-4 slot.
 * Body = Quaternius UAL rig (hidden driver) + Universal Base Character head + Ranger outfit, colourway 3 (all CC0), with a
 * generated tricorn, the Pirate Kit cutlass (CC0) and the CC0 Poly Haven wicker basket on the back holding the real fruit meshes.
 */
UCLASS()
class RIPERUN_API ARRPirateCharacter : public ACharacter, public IRRPlayerInput, public IRRKnockable, public IRRPowerHolder
{
	GENERATED_BODY()

public:
	ARRPirateCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<URRBasketComponent> Basket;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<URRPickerComponent> Picker;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<URRPowerComponent> Power;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<URRGameFeelComponent> GameFeel;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> BasketMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Bandana;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Cutlass;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> IceBlock;
	/** Ring of the active power's colour, projected onto the ground at the feet (a flat disc sank into slopes). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RipeRun") TObjectPtr<class UDecalComponent> PowerAura;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> AuraMID;
	ERRFruitType AuraType = ERRFruitType::None;

	// ---- Tuning ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float WalkSpeed = 520.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float JumpZ = 460.0f;
	/** Turn speed toward the move direction (deg/s): 720 read as a snap. Provisional (C8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float TurnRate = 480.0f;
	// ---- Jump feel (upgrade 2, reviewer: "jumping mechanics"). Provisional (C8). ----
	/** Gravity multiplier while falling: shorter hang time, a snappier arc. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FallGravityMul = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CoyoteTime = 0.12f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float JumpBufferTime = 0.12f;
	/** Basket weight: each carried fruit cuts run speed and jump height by this fraction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float WeightPerFruit = 0.05f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float JumpWeightPerFruit = 0.05f;
	// ---- Action camera: leaps and glides pull back and swing to the side; speed widens the view. ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ActionCamDistance = 180.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ActionCamPitch = -7.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ActionCamYaw = 28.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ActionCamFOV = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ActionCamBlendSpeed = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ActionCamMinAir = 0.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float ActionCamMinSpeed = 700.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SpeedFOV = 4.0f;
	/** Tree canopies block the CameraCanopy trace: the arm shortens so the camera never sits inside the leaves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CanopyProbeRadius = 30.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CanopyMinArm = 140.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CanopyPullInSpeed = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CanopyReleaseSpeed = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float AirControl = 0.55f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CameraDistance = 650.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CameraPitch = -18.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CameraYaw = 0.0f;
	/** Mouse look (user 2026-11-17): pitch range added to CameraPitch (down, up), and how fast the orbit eases to the mouse. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float LookPitchDown = -30.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float LookPitchUp = 12.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float LookSmoothing = 18.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CameraFOV = 70.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CameraLag = 6.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CameraFocusHeight = 110.0f;
	/** The camera looks this far ahead of the pirate along the route (+X). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CameraLead = 120.0f;
	/** Vertical follow is softer than horizontal (big bounces don't yank the frame). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CameraZLag = 3.0f;
	/** Follow speed when the pirate drops below the frame height (landing after a bounce): fast so he never leaves the frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CameraZDropLag = 9.0f;
	/** The frame height never trails more than this far above or below the pirate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CameraZMaxGap = 90.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float StepDistance = 120.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float TossSpeed = 620.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float TossUp = 420.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SmashReach = 95.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SmashCooldown = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MeshYaw = -90.0f;
	/** Foot grounding: the mesh drops onto the surface under the root (on slopes the capsule rests on its rim). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float MaxFootDrop = 40.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FootGroundSpeed = 14.0f;
	/** Extra sink so soles meet the sand instead of hovering on the collision skin. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SoleSink = 0.0f;
	/** Feet probe a stride ahead and behind the root (cm); the mesh may also rise this much onto higher sand (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FootProbeStride = 28.0f;
	/** Steepest beach the pirate can stand and walk on (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float WalkableSlope = 56.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float FootMaxRaise = 12.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FName BackBone = TEXT("spine_03");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FName HeadBone = TEXT("Head");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FVector BasketOffset = FVector(0.0f, -22.0f, -14.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FRotator BasketRotation = FRotator(0.0f, 0.0f, -8.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float BasketScale = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FVector BandanaOffset = FVector(0.0f, -1.0f, 15.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FRotator BandanaRotation = FRotator(0.0f, 90.0f, 0.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float BandanaScale = 1.04f;
	/** Hat on the head bone (mesh and material names under the match config roots): our generated tricorn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FName HatMeshName = TEXT("Tricorn");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FName HatMaterialName = TEXT("Hat");
	/** Cutlass on the left hip: placed in actor space at spawn (X forward, Y right, Z up from the capsule centre), then
	 * welded to the pelvis so it swings with the hips. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FName CutlassBone = TEXT("pelvis");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FVector CutlassActorOffset = FVector(-3.0f, -22.0f, 8.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") FRotator CutlassActorRotation = FRotator(-160.0f, 0.0f, 0.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float CutlassScale = 0.55f;
	/** Fruit sitting in the back basket, one per slot (local offsets on the basket). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") TArray<FVector> BasketFruitOffsets;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float BasketFruitScale = 0.7f;

	// ---- Assets ----
	UPROPERTY(EditAnywhere, Category = "Assets") TSoftObjectPtr<USkeletalMesh> BodyMesh;
	UPROPERTY(EditAnywhere, Category = "Assets") TSoftObjectPtr<UMaterialInterface> InvisibleMaterial;
	UPROPERTY(EditAnywhere, Category = "Assets") TArray<FRRFollowerPart> Followers;
	/** Followers with no material list get these by slot name: outfit cloth (slot name contains "Ranger") and skin. */
	UPROPERTY(EditAnywhere, Category = "Assets") TSoftObjectPtr<UMaterialInterface> OutfitMaterial;
	UPROPERTY(EditAnywhere, Category = "Assets") TSoftObjectPtr<UMaterialInterface> SkinMaterial;
	UPROPERTY(EditAnywhere, Category = "Assets") TSoftObjectPtr<UStaticMesh> CutlassAsset;
	UPROPERTY(EditAnywhere, Category = "Assets") TMap<FName, TSoftObjectPtr<UAnimSequence>> Clips;
	UPROPERTY(EditAnywhere, Category = "Assets") TSubclassOf<ARRThrownFruit> ThrownFruitClass;

	// IRRPlayerInput
	virtual void RR_Move(const FVector2D& Axis) override { MoveAxis = Axis; }
	virtual void RR_Look(const FVector2D& DeltaDegrees) override;
	virtual void RR_JumpPressed() override;
	virtual void RR_JumpReleased() override;
	virtual void RR_Pick() override;
	virtual void RR_Eat() override;
	virtual void RR_Toss() override;
	virtual void RR_SelectSlot(int32 Slot) override;
	virtual void RR_CycleSlot(int32 Direction) override;
	virtual bool RR_IsLocked() const override { return bLocked; }
	virtual void RR_SetLocked(bool bInLocked) override;
	virtual void RR_Celebrate(bool bWon) override;

	// IRRKnockable
	virtual void RR_Knockback(const FVector& Velocity, float StunSeconds) override;
	virtual void RR_Launch(const FVector& Velocity) override;
	virtual void RR_Hold(float Seconds) override;

	// IRRPowerHolder
	virtual int32 RR_SmashHits() const override;
	virtual ERRFruitType RR_ActivePower() const override;

	/** Sea fall: stop, bob in the water with the swim clip. Respawn: back on the checkpoint, everything reset. */
	virtual void RR_EnterSea() override;
	virtual void RR_RespawnAt(const FVector& Location) override;
	bool IsInSea() const { return bInSea; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnJumped_Implementation() override;
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;

protected:
	virtual void BeginPlay() override;

private:
	void Key(FName Id);
	void PlayClip(FName Clip, bool bLoop, float Rate = 1.0f, bool bUpperBody = false);
	void UpdateFootGrounding(float Dt);
	void UpdateMovementModifiers(float Dt);
	float CarryLoad(float PerFruit) const;
	class URRPirateAnimInstance* Anim() const;
	void UpdateCamera(float Dt);
	void UpdateBasketFruit();
	void TrySmash(float Dt);
	UFUNCTION() void HandleBasketChanged();
	UFUNCTION() void HandleDig(FVector Location, float Seconds);

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> BasketFruit;
	FVector2D MoveAxis = FVector2D::ZeroVector;
	bool bLocked = true;
	bool bInSea = false;
	float StunLeft = 0.0f;
	float HoldLeft = 0.0f;
	float StepAccum = 0.0f;
	float SmashClock = 0.0f;
	float ActionLeft = 0.0f;
	FVector JumpFrom = FVector::ZeroVector;
	float JumpClock = -1.0f;
	float CameraZ = 0.0f;
	bool bMeasure = false;
	bool bWasFrozen = false;
	bool bDebugCam = false;
	float MeshGroundOffset = 0.0f;
	float GroundedClock = 0.0f;
	float JumpBufferLeft = 0.0f;
	float AirClock = 0.0f;
	float ActionAlpha = 0.0f;
	float CanopyArm = -1.0f;
	float ControlYaw = 0.0f;
	float BaseControlYaw = 0.0f;
	FVector2D LookWant = FVector2D::ZeroVector; // (yaw, pitch) offsets the mouse asks for
	FVector2D LookNow = FVector2D::ZeroVector;  // eased offsets the camera uses
	FTransform DebugCam;
};
