// Copyright Ripe Run. All Rights Reserved.

#include "Components/RRPowerComponent.h"
#include "Actors/RRIceStrip.h"
#include "Data/RRMatchConfig.h"
#include "Framework/RREventSubsystem.h"
#include "Interfaces/RRInterfaces.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "RipeRun.h"

URRPowerComponent::URRPowerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	IceStripClass = ARRIceStrip::StaticClass();
}

ACharacter* URRPowerComponent::Char() const
{
	return Cast<ACharacter>(GetOwner());
}

UCharacterMovementComponent* URRPowerComponent::Move() const
{
	const ACharacter* C = Char();
	return C ? C->GetCharacterMovement() : nullptr;
}

void URRPowerComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UCharacterMovementComponent* M = Move())
	{
		BaseJumpZ = M->JumpZVelocity;
		BaseWalkSpeed = M->MaxWalkSpeed;
		BaseGravity = M->GravityScale;
		BaseAirControl = M->AirControl;
		bCached = true;
	}
}

void URRPowerComponent::Restore()
{
	UCharacterMovementComponent* M = Move();
	if (!M || !bCached)
	{
		return;
	}
	M->JumpZVelocity = BaseJumpZ;
	M->MaxWalkSpeed = BaseWalkSpeed;
	M->GravityScale = BaseGravity;
	M->AirControl = BaseAirControl;
	if (M->MovementMode == MOVE_None)
	{
		M->SetMovementMode(MOVE_Falling);
	}
	bGliding = false;
}

void URRPowerComponent::Cancel()
{
	if (!bActive)
	{
		return;
	}
	const FRRFruitPowerRow Ended = Row;
	bActive = false;
	Restore();
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnPowerEnded.Broadcast(Ended.Type, Ended.Band);
	}
}

const FRRFruitPowerRow* URRPowerComponent::Eat(ERRFruitType Type, ERRRipeBand Band)
{
	const URRMatchConfig* Config = URRMatchConfig::Get(this);
	const FRRFruitPowerRow* Found = Config && Config->FruitPowers ? Config->FruitPowers->FindRow<FRRFruitPowerRow>(RRFruit::RowName(Type, Band), TEXT("Eat"), false) : nullptr;
	if (!Found)
	{
		UE_LOG(LogRipeRun, Warning, TEXT("[RipeRun] No power row %s"), *RRFruit::RowName(Type, Band).ToString());
		return nullptr;
	}
	Cancel();
	Row = *Found;
	bActive = Row.Duration > 0.0f;
	TimeLeft = Row.Duration;
	BounceClock = 0.0f;
	UCharacterMovementComponent* M = Move();
	ACharacter* C = Char();
	if (M && bCached)
	{
		M->JumpZVelocity = BaseJumpZ * Row.JumpMul;
		M->MaxWalkSpeed = BaseWalkSpeed * Row.SpeedMul;
		if (Row.GlideFallSpeed > 0.0f)
		{
			M->AirControl = GlideAirControl;
		}
		if (Row.bFreeze)
		{
			M->StopMovementImmediately();
			M->DisableMovement();
		}
		if (Row.LiftZ > 0.0f && C)
		{
			C->LaunchCharacter(FVector(0.0f, 0.0f, Row.LiftZ), false, true);
			M->GravityScale = LiftGravityScale;
		}
	}
	URREventSubsystem* E = URREventSubsystem::Get(this);
	const FVector Loc = GetOwner()->GetActorLocation();
	if (Row.StripLength > 0.0f && IceStripClass)
	{
		FVector Fwd = GetOwner()->GetActorForwardVector() * FVector(1.0f, 1.0f, 0.0f);
		Fwd = Fwd.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		const IRRMatchInfo* Mi = Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode());
		const FVector Start(Loc.X - Fwd.X * StripBackOffset, Loc.Y - Fwd.Y * StripBackOffset, StripSurfaceZ + (Mi ? Mi->RR_TideZ() : 0.0f)); // floats on the risen tide
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ARRIceStrip* Strip = GetWorld()->SpawnActor<ARRIceStrip>(IceStripClass, Start, Fwd.Rotation(), P))
		{
			Strip->Init(Row.StripLength + StripBackOffset, Row.StripSeconds);
		}
		if (E)
		{
			E->OnIceStrip.Broadcast(Start + Fwd * (Row.StripLength * 0.5f), Row.StripLength);
		}
	}
	if (Row.TimeBonus > 0.0f)
	{
		if (IRRMatchInfo* Match = Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode()))
		{
			Match->RR_AddTime(Row.TimeBonus);
		}
		if (E)
		{
			E->OnTimeBonus.Broadcast(Row.TimeBonus, Loc);
		}
	}
	if (Row.bFreeze && E)
	{
		E->OnFrozen.Broadcast(Loc, Row.Duration);
	}
	if (E && !Row.Callout.IsEmpty())
	{
		E->OnNotice.Broadcast(Row.Callout, Band == ERRRipeBand::Overripe);
	}
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Power %s for %.1fs (jump x%.2f, glide %.0f, strip %.0f, smash %d)"),
		*RRFruit::RowName(Type, Band).ToString(), Row.Duration, Row.JumpMul, Row.GlideFallSpeed, Row.StripLength, Row.SmashHits);
	return &Row;
}

void URRPowerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bActive)
	{
		return;
	}
	UCharacterMovementComponent* M = Move();
	ACharacter* C = Char();
	if (!M || !C)
	{
		return;
	}
	// Glide: clamp the fall and carry the pirate forward along the facing.
	bGliding = false;
	if (Row.GlideFallSpeed > 0.0f && M->IsFalling() && M->Velocity.Z < 0.0f)
	{
		bGliding = true;
		FVector V = M->Velocity;
		V.Z = FMath::Max(V.Z, -Row.GlideFallSpeed);
		FVector Flat(V.X, V.Y, 0.0f);
		const FVector Fwd = Flat.SizeSquared() > 100.0f ? Flat.GetSafeNormal() : C->GetActorForwardVector();
		Flat = FMath::VInterpTo(Flat, Fwd * Row.GlideForward, DeltaTime, GlideSteer);
		M->Velocity = FVector(Flat.X, Flat.Y, V.Z);
	}
	// Backfire: bounce on a timer.
	if (Row.AutoBounceInterval > 0.0f)
	{
		BounceClock -= DeltaTime;
		if (BounceClock <= 0.0f && !M->IsFalling())
		{
			BounceClock = Row.AutoBounceInterval;
			C->LaunchCharacter(FVector(0.0f, 0.0f, Row.AutoBounceZ), false, true);
		}
	}
	// Backfire: blown downwind with no control.
	if (Row.DriftSpeed > 0.0f)
	{
		const FVector Wind = WindDirection.GetSafeNormal2D();
		FVector V = M->Velocity;
		const FVector Flat = FMath::VInterpTo(FVector(V.X, V.Y, 0.0f), Wind * Row.DriftSpeed, DeltaTime, 2.0f);
		V.X = Flat.X;
		V.Y = Flat.Y;
		V.Z = FMath::Max(V.Z, -90.0f);
		M->Velocity = V;
		if (M->IsMovingOnGround())
		{
			M->SetMovementMode(MOVE_Falling);
		}
	}
	TimeLeft -= DeltaTime;
	if (TimeLeft <= 0.0f)
	{
		Cancel();
	}
}
