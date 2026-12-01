// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "RRTypes.generated.h"

class UStaticMesh;
class UMaterialInterface;

UENUM(BlueprintType)
enum class ERRFruitType : uint8
{
	None,
	Spring,
	Wing,
	Frost,
	Iron,
	Golden
};

UENUM(BlueprintType)
enum class ERRRipeBand : uint8
{
	Green,
	Ripe,
	Overripe
};

UENUM(BlueprintType)
enum class ERRMatchState : uint8
{
	Ready,
	Active,
	Victory,
	Defeat
};

UENUM(BlueprintType)
enum class ERRDefeatReason : uint8
{
	None,
	LostAtSea,
	TideCameIn
};

/** One power, keyed "<Type>.<Band>" (e.g. Spring.Ripe). Every number of every power lives here. */
USTRUCT(BlueprintType)
struct FRRFruitPowerRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") ERRFruitType Type = ERRFruitType::None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") ERRRipeBand Band = ERRRipeBand::Green;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float Duration = 3.0f;
	/** Multiplier on the jump launch speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float JumpMul = 1.0f;
	/** Aimed leap: horizontal launch speed (cm/s) on jump; a forward arc instead of a tall pop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float LeapForward = 0.0f;
	/** Multiplier on walk speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float SpeedMul = 1.0f;
	/** Glide: maximum fall speed while falling (0 = no glide). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float GlideFallSpeed = 0.0f;
	/** Glide: horizontal speed pushed along the facing while gliding. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float GlideForward = 0.0f;
	/** Frost: ice strip length (0 = none) and lifetime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float StripLength = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float StripSeconds = 0.0f;
	/** Iron: hits dealt to a barricade on contact. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") int32 SmashHits = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") bool bNoJump = false;
	/** Backfire: frozen in an ice block. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") bool bFreeze = false;
	/** Backfire: bounce on a timer with weak steering. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float AutoBounceInterval = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float AutoBounceZ = 0.0f;
	/** Backfire: lifted and blown downwind with no control. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float LiftZ = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float DriftSpeed = 0.0f;
	/** 0..1 share of player steering kept while this power runs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float ControlScale = 1.0f;
	/** Seconds added to the tide (golden fruit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") float TimeBonus = 0.0f;
	/** Short line shown when this power starts (HUD notice). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power") FText Callout;
};

/** One island of the chain: an ellipse with a plateau, plus the mesh baked by Tools/generate_meshes.py. */
USTRUCT(BlueprintType)
struct FRRIslandRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Island") int32 Index = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Island") FVector Center = FVector::ZeroVector;
	/** Route range along X that counts as "on this island" (for progress and respawn). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Island") float MinX = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Island") float MaxX = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Island") FVector Checkpoint = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Island") TSoftObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Island") FText DisplayName;
	/** One short line telling the player what this island asks of them (shown under the objective). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Island") FText Goal;
};

UENUM(BlueprintType)
enum class ERRPlacementKind : uint8
{
	Prop,
	Tree,
	Sign,
	Barricade,
	Chest,
	/** Snap trap (buried jaws). */
	Trap,
	/** Floating barrel that sinks under you. */
	Float,
	/** Rope bridge of falling planks; Param = "x;y;z" of the far end. */
	Bridge,
	/** Blowhole geyser; Param = launch speed (cm/s). */
	Geyser,
	/** Patrolling crab; Param = "x;y" of the far patrol end. */
	Crab,
	/** Rolling barrels down a slope; Param = "x;y" where they roll to. */
	Roller,
	/** A doubloon (Location.Z is the height above ground). */
	Coin,
	/** A cannon ship offshore; Param = "minIsland;maxIsland;volley". */
	Ship,
	/** Visual floater riding the swell (Mesh/Material/Scale); Param = swell share (1 = full). */
	Drift,
	/** Gulls wheeling overhead; Param = "count;radius;height". */
	Flock
};

/** Everything placed on the islands: props, fruit trees, shore signs, the barricade and the chest. */
USTRUCT(BlueprintType)
struct FRRPlacementRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") ERRPlacementKind Kind = ERRPlacementKind::Prop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") FVector Location = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") float Yaw = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") FVector Scale = FVector(1.0f);
	/** Trace down to the island surface and sit on it (Location.Z is then an offset). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") bool bSnapToGround = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") bool bCollide = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") TSoftObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") TSoftObjectPtr<UMaterialInterface> Material;
	/** Trees: fruit type and the starting ripeness of each hanging spot ("0.62;0.20;0.15"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") ERRFruitType Fruit = ERRFruitType::None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") FString Spots;
	/** Signs: which fruit glyphs the board shows ("Spring;Wing"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement") FString Param;
};

UENUM(BlueprintType)
enum class ERRBotAction : uint8
{
	MoveTo,
	Pick,
	Select,
	Eat,
	Toss,
	Jump,
	WaitBand,
	Wait,
	Checkpoint,
	Dig,
	/** Run at the nearest crab and jump on it. */
	Stomp
};

/** One step of the autoplay route (P22). The bot plays through the same input interface as a human. */
USTRUCT(BlueprintType)
struct FRRBotStepRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot") ERRBotAction Action = ERRBotAction::MoveTo;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot") FVector Target = FVector::ZeroVector;
	/** Basket slot (0-based) for Pick / Select / Eat / Toss / WaitBand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot") int32 Slot = 0;
	/** MoveTo: arrive radius. Wait: seconds. Jump: hold forward seconds after the press. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot") float Param = 60.0f;
	/** MoveTo: keep running straight through the target instead of stopping (launch runs). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot") bool bRunThrough = false;
	/** WaitBand: the band to wait for. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot") ERRRipeBand Band = ERRRipeBand::Ripe;
	/** Checkpoint: the island index this step resumes from after a sea fall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot") int32 Island = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot") FString Note;
};

namespace RRFruit
{
	inline FName TypeName(ERRFruitType T)
	{
		switch (T)
		{
		case ERRFruitType::Spring: return TEXT("Spring");
		case ERRFruitType::Wing: return TEXT("Wing");
		case ERRFruitType::Frost: return TEXT("Frost");
		case ERRFruitType::Iron: return TEXT("Iron");
		case ERRFruitType::Golden: return TEXT("Golden");
		default: return TEXT("None");
		}
	}

	inline FName BandName(ERRRipeBand B)
	{
		switch (B)
		{
		case ERRRipeBand::Ripe: return TEXT("Ripe");
		case ERRRipeBand::Overripe: return TEXT("Overripe");
		default: return TEXT("Green");
		}
	}

	inline FName RowName(ERRFruitType T, ERRRipeBand B)
	{
		return FName(*FString::Printf(TEXT("%s_%s"), *TypeName(T).ToString(), *BandName(B).ToString()));
	}
}
