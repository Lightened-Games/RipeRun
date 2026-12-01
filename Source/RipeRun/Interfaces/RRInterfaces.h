// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Data/RRTypes.h"
#include "RRInterfaces.generated.h"

class URRMatchConfig;

/** The match (GameMode) as seen by HUD, bot and actors. No one casts to the GameMode class. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URRMatchInfo : public UInterface { GENERATED_BODY() };
class IRRMatchInfo
{
	GENERATED_BODY()
public:
	virtual const URRMatchConfig* RR_Config() const = 0;
	virtual ERRMatchState RR_State() const = 0;
	virtual ERRDefeatReason RR_DefeatReason() const = 0;
	virtual float RR_TimeLeft() const = 0;
	virtual float RR_Elapsed() const = 0;
	virtual int32 RR_Falls() const = 0;
	virtual int32 RR_Island() const = 0;
	virtual int32 RR_NumIslands() const = 0;
	virtual int32 RR_FruitEaten() const = 0;
	virtual int32 RR_RipeEats() const = 0;
	/** Current sea level above its rest height (cm): the rising tide. */
	virtual float RR_TideZ() const = 0;
	virtual bool RR_IsAutoplay() const = 0;
	virtual void RR_RequestRestart() = 0;
	/** A fruit power just added seconds to the tide. */
	virtual void RR_AddTime(float Seconds) = 0;
	/** The chest was dug up: start Victory after the dig. */
	virtual void RR_ReportDig(float DigSeconds) = 0;
	/** A doubloon was collected (coins, crabs). */
	virtual void RR_AddCoin(const FVector& Location) = 0;
	virtual int32 RR_Coins() const = 0;
	virtual int32 RR_TotalCoins() const = 0;
	/** 1-3 stars on victory (win, most doubloons, no falls); 0 otherwise. */
	virtual int32 RR_Stars() const = 0;
};

/** Everything a player (or the bot) can press. The controller and the bot both go through this. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URRPlayerInput : public UInterface { GENERATED_BODY() };
class IRRPlayerInput
{
	GENERATED_BODY()
public:
	virtual void RR_Move(const FVector2D& Axis) = 0;
	/** Mouse look (degrees): orbits the follow camera; movement follows the camera's yaw. */
	virtual void RR_Look(const FVector2D& DeltaDegrees) {}
	virtual void RR_JumpPressed() = 0;
	virtual void RR_JumpReleased() = 0;
	virtual void RR_Pick() = 0;
	virtual void RR_Eat() = 0;
	virtual void RR_Toss() = 0;
	virtual void RR_SelectSlot(int32 Slot) = 0;
	virtual void RR_CycleSlot(int32 Direction) = 0;
	virtual bool RR_IsLocked() const = 0;
	virtual void RR_SetLocked(bool bLocked) = 0;
	virtual void RR_Celebrate(bool bWon) = 0;
	/** Sea fall: stop and bob in the water. */
	virtual void RR_EnterSea() = 0;
	/** Back on a checkpoint with velocity and powers cleared. */
	virtual void RR_RespawnAt(const FVector& Location) = 0;
};

/** A fruit tree (or the golden bush): fruit hanging at spots that can be picked. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URRPickable : public UInterface { GENERATED_BODY() };
class IRRPickable
{
	GENERATED_BODY()
public:
	/** Nearest hanging fruit within Reach of From. */
	virtual bool RR_FindFruit(const FVector& From, float Reach, int32& OutSpot, FVector& OutLocation) const = 0;
	virtual bool RR_TakeFruit(int32 Spot, ERRFruitType& OutType, float& OutRipeness) = 0;
	virtual ERRFruitType RR_FruitType() const = 0;
	virtual float RR_SpotRipeness(int32 Spot) const = 0;
	virtual int32 RR_NumSpots() const = 0;
	virtual FVector RR_SpotLocation(int32 Spot) const = 0;
};

/** Something an iron-heavy pirate can break. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URRSmashable : public UInterface { GENERATED_BODY() };
class IRRSmashable
{
	GENERATED_BODY()
public:
	/** Returns true when this hit broke it. */
	virtual bool RR_Smash(int32 Hits, AActor* By, const FVector& Direction) = 0;
	virtual bool RR_IsBroken() const = 0;
};

/** Anything a gull can knock about. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URRKnockable : public UInterface { GENERATED_BODY() };
class IRRKnockable
{
	GENERATED_BODY()
public:
	virtual void RR_Knockback(const FVector& Velocity, float StunSeconds) = 0;
	/** A helpful launch (geyser, crab bounce): velocity is set, no stun, no hit reaction. */
	virtual void RR_Launch(const FVector& Velocity) = 0;
	/** Held in place (snap trap) for this long. */
	virtual void RR_Hold(float Seconds) = 0;
};

/** Things on the ground worth jumping over (rolling barrels, crabs, armed traps): xyz centre, w radius. The bot reads these. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URRJumpHazard : public UInterface { GENERATED_BODY() };
class IRRJumpHazard
{
	GENERATED_BODY()
public:
	virtual void RR_GetJumpHazards(TArray<FVector4>& Out) const = 0;
};

/** The current power of an actor, read by barricades. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URRPowerHolder : public UInterface { GENERATED_BODY() };
class IRRPowerHolder
{
	GENERATED_BODY()
public:
	virtual int32 RR_SmashHits() const = 0;
	virtual ERRFruitType RR_ActivePower() const = 0;
};

/** The island chain: progress, checkpoints, the chest. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URRCourse : public UInterface { GENERATED_BODY() };
class IRRCourse
{
	GENERATED_BODY()
public:
	virtual int32 RR_IslandAt(const FVector& Location) const = 0;
	virtual FVector RR_Checkpoint(int32 Island) const = 0;
	virtual int32 RR_NumIslands() const = 0;
	virtual FVector RR_ChestLocation() const = 0;
	/** The island's one-line goal for the HUD. */
	virtual FText RR_IslandGoal(int32 Island) const = 0;
	/** Doubloons placed this round (coins + crabs). */
	virtual int32 RR_TotalCoins() const = 0;
};

/** Anything that marks ground about to be hit (xyz centre, w radius): cannon rings today. The bot reads these to dodge. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URRDangerSource : public UInterface { GENERATED_BODY() };
class IRRDangerSource
{
	GENERATED_BODY()
public:
	virtual void RR_GetDangers(TArray<FVector4>& Out) const = 0;
};

/** The treasure: a dig spot. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URRDiggable : public UInterface { GENERATED_BODY() };
class IRRDiggable
{
	GENERATED_BODY()
public:
	virtual bool RR_CanDig() const = 0;
	/** Starts the dig; returns its length in seconds. */
	virtual float RR_Dig(AActor* Digger) = 0;
};
