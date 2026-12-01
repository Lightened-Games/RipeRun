// Copyright Ripe Run. All Rights Reserved.

#include "Actors/RRHazards.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Feedback/RRFeedback.h"
#include "Framework/RREventSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "RipeRun.h"

#define LOCTEXT_NAMESPACE "RipeRun"

// ------------------------------------------------------------------ helpers
namespace RRHazard
{
	APawn* Player(const UObject* Ctx)
	{
		const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
		const APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		return PC ? PC->GetPawn() : nullptr;
	}

	static const IRRMatchInfo* Match(const UObject* Ctx)
	{
		const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
		return W ? Cast<IRRMatchInfo>(W->GetAuthGameMode()) : nullptr;
	}

	float TideZ(const UObject* Ctx)
	{
		const IRRMatchInfo* M = Match(Ctx);
		return M ? M->RR_TideZ() : 0.0f;
	}

	bool IsActive(const UObject* Ctx)
	{
		const IRRMatchInfo* M = Match(Ctx);
		return M && M->RR_State() == ERRMatchState::Active;
	}

	FVector Feet(const APawn* P)
	{
		return P ? P->GetActorLocation() - FVector(0.0f, 0.0f, 90.0f) : FVector::ZeroVector;
	}

	UStaticMeshComponent* AddPart(AActor* Owner, USceneComponent* Parent, FName Mesh, FName Material, bool bCollide)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
		C->SetupAttachment(Parent);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(RRFeedback::FindMesh(Owner, Mesh));
		if (!Material.IsNone())
		{
			if (UMaterialInterface* M = RRFeedback::FindMaterial(Owner, Material))
			{
				C->SetMaterial(0, M);
			}
		}
		C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
		C->SetReceivesDecals(false);
		C->SetCanEverAffectNavigation(false);
		C->RegisterComponent();
		Owner->AddInstanceComponent(C);
		return C;
	}

	float WaveZ(const UObject* Ctx, float X, float Y)
	{
		// Keep in step with M_RR_Sea's world position offset (Tools/Editor/build_content.py, stage materials).
		const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
		const float T = W ? W->GetTimeSeconds() : 0.0f;
		return 7.0f * FMath::Sin(UE_TWO_PI * (X * 0.0011f + Y * 0.0004f + 0.20f * T))
			+ 4.0f * FMath::Sin(UE_TWO_PI * (-X * 0.0006f + Y * 0.0019f + 0.27f * T));
	}

	float FitScale(const UStaticMeshComponent* C, float Size)
	{
		const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr;
		if (!M)
		{
			return 1.0f;
		}
		const FVector E = M->GetBounds().BoxExtent;
		return Size / FMath::Max(2.0f * FMath::Max(E.X, E.Y), 1.0f);
	}

	/** Hazard sounds fade with distance from the player (they were heard island-wide; user: "reduce crab sound"). */
	static void Sfx(const UObject* Ctx, FName Cue, const FVector& Where, float Volume = 1.0f, float Pitch = 1.0f, float Range = 1800.0f)
	{
		const APawn* P = Player(Ctx);
		const float D = P ? FVector::Dist(P->GetActorLocation(), Where) : 0.0f;
		const float K = FMath::Clamp(1.0f - D / FMath::Max(Range, 1.0f), 0.0f, 1.0f);
		if (K > 0.02f)
		{
			RRFeedback::Sound(Ctx, Cue, Where, Volume * K * K, Pitch);
		}
	}

	static void Hit(const UObject* Ctx, const FVector& Where)
	{
		if (URREventSubsystem* E = URREventSubsystem::Get(Ctx))
		{
			E->OnPlayerHit.Broadcast(Where, 1.0f);
		}
	}

	static void Prompt(const UObject* Ctx, FName Id, const FText& Text, const FVector& Where, bool bDanger)
	{
		if (URREventSubsystem* E = URREventSubsystem::Get(Ctx))
		{
			E->PromptOnce(Id, Text, Where, bDanger);
		}
	}

	static void AddCoin(const UObject* Ctx, const FVector& Where)
	{
		const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
		if (IRRMatchInfo* M = W ? Cast<IRRMatchInfo>(W->GetAuthGameMode()) : nullptr)
		{
			M->RR_AddCoin(Where);
		}
	}
}

// ------------------------------------------------------------------ snap trap
ARRSnapTrap::ARRSnapTrap()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Tags.Add(TEXT("RR.Trap"));
}

void ARRSnapTrap::BeginPlay()
{
	Super::BeginPlay();
	Base = RRHazard::AddPart(this, Root, TEXT("TrapBase"), TEXT("TrapMetal"));
	JawA = RRHazard::AddPart(this, Root, TEXT("TrapJaw"), TEXT("TrapMetal"));
	JawB = RRHazard::AddPart(this, Root, TEXT("TrapJaw"), TEXT("TrapMetal"));
	const float S = Size / 90.0f; // the generated trap is 90 cm across
	for (UStaticMeshComponent* C : { Base.Get(), JawA.Get(), JawB.Get() })
	{
		C->SetRelativeScale3D(FVector(S));
		C->SetCastShadow(true);
	}
	JawB->SetRelativeRotation(FRotator(0.0f, 180.0f, 0.0f));
}

void ARRSnapTrap::RR_GetJumpHazards(TArray<FVector4>& Out) const
{
	if (Closed < 0.0f)
	{
		Out.Add(FVector4(GetActorLocation(), TriggerRadius));
	}
}

void ARRSnapTrap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	float Roll = 0.0f; // open: jaws flat on the sand
	if (Closed >= 0.0f)
	{
		Closed += DeltaSeconds;
		Roll = -86.0f * FMath::Clamp(Closed / 0.07f, 0.0f, 1.0f);
		if (Closed > RearmSeconds)
		{
			Roll = -86.0f * (1.0f - FMath::Clamp((Closed - RearmSeconds) / 0.4f, 0.0f, 1.0f));
			if (Closed > RearmSeconds + 0.4f)
			{
				Closed = -1.0f;
			}
		}
	}
	else
	{
		Roll = -6.0f * FMath::Max(0.0f, FMath::Sin(Time * 2.3f)) ; // a faint twitch catches the eye
	}
	JawA->SetRelativeRotation(FRotator(0.0f, 0.0f, Roll));
	JawB->SetRelativeRotation(FRotator(0.0f, 180.0f, Roll));
	if (Closed >= 0.0f || !RRHazard::IsActive(this))
	{
		return;
	}
	APawn* P = RRHazard::Player(this);
	const FVector F = RRHazard::Feet(P);
	if (P && FVector::Dist2D(F, GetActorLocation()) < TriggerRadius && FMath::Abs(F.Z - GetActorLocation().Z) < 40.0f)
	{
		Closed = 0.0f;
		if (IRRKnockable* K = Cast<IRRKnockable>(P))
		{
			K->RR_Hold(HoldSeconds);
		}
		RRHazard::Sfx(this, TEXT("Snap"), GetActorLocation());
		RRFeedback::Vfx(this, TEXT("Dust"), GetActorLocation(), FRotator::ZeroRotator, 1.2f);
		RRHazard::Hit(this, F);
		RRHazard::Prompt(this, TEXT("Trap"), LOCTEXT("PTrap", "SNAP TRAP  ·  JUMP OVER THE JAWS"), GetActorLocation(), true);
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Snap trap caught the player"));
	}
}

// ------------------------------------------------------------------ floating barrel
ARRFloatBarrel::ARRFloatBarrel()
{
	PrimaryActorTick.bCanEverTick = true;
	Barrel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Barrel"));
	RootComponent = Barrel;
	Barrel->SetMobility(EComponentMobility::Movable);
	Barrel->SetCollisionProfileName(TEXT("BlockAll"));
	Barrel->SetCanEverAffectNavigation(false);
	Barrel->SetReceivesDecals(false);
	Tags.Add(TEXT("RR.Float"));
}

void ARRFloatBarrel::BeginPlay()
{
	Super::BeginPlay();
	Barrel->SetStaticMesh(RRFeedback::FindMesh(this, TEXT("Barrel")));
	const float S = RRHazard::FitScale(Barrel, Diameter);
	Barrel->SetWorldScale3D(FVector(S));
	const UStaticMesh* M = Barrel->GetStaticMesh();
	TopLocal = M ? M->GetBounds().GetBox().Max.Z * S : 50.0f;
	Time = FMath::FRand() * 6.0f;
}

void ARRFloatBarrel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	const APawn* P = RRHazard::Player(this);
	const FVector F = RRHazard::Feet(P);
	const float Top = GetActorLocation().Z + TopLocal;
	const bool bOn = P && FVector::Dist2D(F, GetActorLocation()) < Diameter * 0.5f + 15.0f && FMath::Abs(F.Z - Top) < 30.0f;
	if (bOn)
	{
		Stand += DeltaSeconds;
		Away = 0.0f;
		if (Stand > SinkDelay)
		{
			Sunk = FMath::Min(SinkDepth, Sunk + SinkSpeed * DeltaSeconds);
			if (!bCreaked)
			{
				bCreaked = true;
				RRHazard::Sfx(this, TEXT("Creak"), GetActorLocation(), 0.8f, FMath::FRandRange(0.9f, 1.1f));
				RRFeedback::Vfx(this, TEXT("Splash"), GetActorLocation() + FVector(0, 0, TopLocal * 0.3f), FRotator(90, 0, 0), 0.6f);
				RRHazard::Prompt(this, TEXT("Float"), LOCTEXT("PFloat", "BARRELS SINK  ·  KEEP HOPPING"), GetActorLocation(), true);
			}
		}
	}
	else
	{
		Stand = 0.0f;
		Away += DeltaSeconds;
		if (Away > ResetDelay)
		{
			Sunk = FMath::Max(0.0f, Sunk - RiseSpeed * DeltaSeconds);
			bCreaked = Sunk > 0.0f ? bCreaked : false;
		}
	}
	const FVector Here = GetActorLocation();
	// Landing: a damped dip (deeper the harder he lands) and a splash ring; standing: a little weight and a tilt toward
	// the feet; afloat: the swell.
	if (bOn && !bWasOn)
	{
		DipVel -= FMath::Clamp(140.0f + FMath::Abs(P->GetVelocity().Z) * 0.25f, 140.0f, 360.0f);
		RRFeedback::Vfx(this, TEXT("Splash"), FVector(Here.X, Here.Y, RRHazard::TideZ(this) + 4.0f), FRotator(90, 0, 0), 0.45f);
		RRHazard::Sfx(this, TEXT("Plop"), Here, 0.5f, FMath::FRandRange(0.8f, 1.0f), 1400.0f);
	}
	bWasOn = bOn;
	const float Weight = bOn ? -9.0f : 0.0f;
	DipVel += (-(Dip - Weight) * 70.0f - DipVel * 6.0f) * DeltaSeconds;
	Dip += DipVel * DeltaSeconds;
	FVector2D WantTilt = FVector2D::ZeroVector;
	if (bOn)
	{
		const FVector Off = GetActorRotation().UnrotateVector(F - Here) / FMath::Max(Diameter * 0.5f, 1.0f);
		WantTilt = FVector2D(FMath::Clamp(Off.X, -1.0f, 1.0f), FMath::Clamp(Off.Y, -1.0f, 1.0f)) * 8.0f;
	}
	Tilt = FMath::Vector2DInterpTo(Tilt, WantTilt, DeltaSeconds, 5.0f);
	const float Swell = RRHazard::WaveZ(this, Here.X, Here.Y);
	SetActorLocationAndRotation(FVector(Here.X, Here.Y, RRHazard::TideZ(this) + TopAboveSea - TopLocal + Swell * 0.8f + Dip - Sunk),
		FRotator(1.5f * FMath::Sin(Time * 1.1f) - Tilt.X, GetActorRotation().Yaw, 2.0f * FMath::Sin(Time * 1.3f + 1.0f) + Tilt.Y));
}

// ------------------------------------------------------------------ rope bridge
ARRRopeBridge::ARRRopeBridge()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Tags.Add(TEXT("RR.Bridge"));
}

void ARRRopeBridge::Setup(const FVector& InEnd)
{
	const FVector Start = GetActorLocation();
	const FVector Span = InEnd - Start;
	const float Len = Span.Size2D();
	Yaw = FRotator(0.0f, Span.Rotation().Yaw, 0.0f);
	const int32 N = FMath::Max(2, FMath::FloorToInt(Len / PlankPitch));
	for (int32 I = 0; I <= N; ++I)
	{
		const float A = (float)I / N;
		FPlank Pl;
		Pl.Rest = Start + Span * A + FVector(0.0f, 0.0f, -18.0f * FMath::Sin(A * PI)); // a gentle sag
		Pl.A = A;
		Pl.Jit = FMath::FRandRange(-1.5f, 1.5f);
		Pl.Mesh = RRHazard::AddPart(this, RootComponent, TEXT("BridgePlank"), TEXT("SignWood"), true);
		Pl.Mesh->SetWorldLocationAndRotation(Pl.Rest, Yaw + FRotator(0.0f, 0.0f, Pl.Jit));
		Pl.Mesh->SetWorldScale3D(FVector(1.0f, HalfWidth / 85.0f, 1.0f));
		Parts.Add(Pl.Mesh);
		Planks.Add(Pl);
	}
	// Rope rails and end posts (visual only).
	BStart = Start;
	BLen = FMath::Max(Len, 1.0f);
	const FVector Side = Yaw.RotateVector(FVector(0.0f, HalfWidth + 6.0f, 0.0f));
	for (const float S : { -1.0f, 1.0f })
	{
		UStaticMeshComponent* R = RRHazard::AddPart(this, RootComponent, TEXT("Rope"), TEXT("Rope"));
		R->SetCastShadow(false); // rope shadows drew long dark lines across the water
		R->SetWorldLocationAndRotation((Start + InEnd) * 0.5f + Side * S + FVector(0, 0, 80.0f), Yaw + FRotator(0.0f, 90.0f, 0.0f));
		R->SetWorldScale3D(FVector(1.0f, Len / 100.0f, 1.0f));
		Parts.Add(R);
		Ropes.Add(R);
		RopeRest.Add(R->GetComponentLocation());
		for (const FVector& E : { Start, InEnd })
		{
			UStaticMeshComponent* Post = RRHazard::AddPart(this, RootComponent, TEXT("SignPost"), TEXT("SignWood"), true);
			Post->SetWorldLocationAndRotation(E + Side * S - FVector(0, 0, 70.0f), Yaw);
			Post->SetWorldScale3D(FVector(1.0f, 1.0f, 1.0f));
			Parts.Add(Post);
		}
	}
}

void ARRRopeBridge::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* P = RRHazard::Player(this);
	const FVector F = RRHazard::Feet(P);
	// Sway: the whole span swings side to side and dips under the runner while he is on it, then settles.
	const FVector Rel = Yaw.UnrotateVector(F - BStart);
	const bool bOnBridge = P && Rel.X > -30.0f && Rel.X < BLen + 30.0f && FMath::Abs(Rel.Y) < HalfWidth + 40.0f && Rel.Z > -80.0f && Rel.Z < 140.0f;
	Sway = FMath::FInterpTo(Sway, bOnBridge ? 1.0f : 0.0f, DeltaSeconds, bOnBridge ? 4.0f : 0.9f);
	SwayT += DeltaSeconds;
	const float Swing = FMath::Sin(SwayT * 3.2f);
	for (int32 I = 0; I < Ropes.Num(); ++I)
	{
		if (Ropes[I]) { Ropes[I]->SetWorldLocation(RopeRest[I] + Yaw.RotateVector(FVector(0.0f, 6.0f * Sway * Swing, -5.0f * Sway))); }
	}
	auto SwayOf = [&](const FPlank& Pl, FVector& Off, float& Roll)
	{
		const float Arch = FMath::Sin(Pl.A * PI);
		const float D = (Pl.A * BLen - Rel.X) / 170.0f;
		Off = FVector(0.0f, 8.0f * Sway * Swing * Arch, -(bOnBridge ? 10.0f * FMath::Exp(-D * D) : 0.0f) * Sway - 3.0f * Sway * Arch);
		Roll = Pl.Jit + 4.0f * Sway * FMath::Sin(SwayT * 3.2f + 0.7f) * Arch;
	};
	for (FPlank& Pl : Planks)
	{
		if (!Pl.Mesh)
		{
			continue;
		}
		if (Pl.Clock < 0.0f)
		{
			FVector Off; float Roll;
			SwayOf(Pl, Off, Roll);
			Pl.Mesh->SetWorldLocationAndRotation(Pl.Rest + Yaw.RotateVector(Off), Yaw + FRotator(0.0f, 0.0f, Roll));
			const FVector Local = Yaw.UnrotateVector(F - Pl.Rest);
			if (P && FMath::Abs(Local.X) < PlankPitch * 0.55f && FMath::Abs(Local.Y) < HalfWidth && FMath::Abs(Local.Z) < 35.0f)
			{
				Pl.Clock = 0.0f;
				RRHazard::Sfx(this, TEXT("Creak"), Pl.Rest, 0.5f, FMath::FRandRange(1.0f, 1.3f));
				RRHazard::Prompt(this, TEXT("Bridge"), LOCTEXT("PBridge", "ROTTEN PLANKS  ·  DON'T STOP"), Pl.Rest, true);
			}
			continue;
		}
		Pl.Clock += DeltaSeconds;
		if (Pl.Clock < DropDelay)
		{
			// Shake: the warning (on top of the sway).
			FVector Off; float Roll;
			SwayOf(Pl, Off, Roll);
			Pl.Mesh->SetWorldLocationAndRotation(Pl.Rest + Yaw.RotateVector(Off) + FVector(0.0f, 0.0f, 2.5f * FMath::Sin(Pl.Clock * 70.0f)), Yaw + FRotator(0.0f, 0.0f, Roll));
		}
		else if (!Pl.bGone)
		{
			if (Pl.Fall == 0.0f)
			{
				Pl.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			Pl.Fall += DeltaSeconds;
			Pl.Mesh->SetWorldLocationAndRotation(Pl.Rest - FVector(0.0f, 0.0f, 490.0f * Pl.Fall * Pl.Fall), Yaw + FRotator(Pl.Fall * 120.0f, 0.0f, Pl.Fall * 70.0f));
			if (Pl.Fall > 1.0f)
			{
				Pl.bGone = true;
				Pl.Mesh->SetVisibility(false);
				RRFeedback::Vfx(this, TEXT("Splash"), Pl.Rest * FVector(1, 1, 0) + FVector(0, 0, RRHazard::TideZ(this)), FRotator(90, 0, 0), 0.5f);
			}
		}
		else if (Pl.Clock > DropDelay + RespawnSeconds)
		{
			const FVector Local = Yaw.UnrotateVector(F - Pl.Rest);
			if (P && FMath::Abs(Local.X) < PlankPitch && FMath::Abs(Local.Y) < HalfWidth + 40.0f && FMath::Abs(Local.Z) < 120.0f)
			{
				continue; // never pop a plank back into the player
			}
			Pl = FPlank{ Pl.Mesh, Pl.Rest };
			Pl.Mesh->SetWorldLocationAndRotation(Pl.Rest, Yaw);
			Pl.Mesh->SetVisibility(true);
			Pl.Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		}
	}
}

// ------------------------------------------------------------------ geyser
ARRGeyser::ARRGeyser()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Tags.Add(TEXT("RR.Geyser"));
}

void ARRGeyser::BeginPlay()
{
	Super::BeginPlay();
	Ring = RRHazard::AddPart(this, Root, TEXT("Ring"), TEXT("RingGold"));
	Ring->SetRelativeLocation(FVector(0, 0, 4.0f));
	Ring->SetWorldScale3D(FVector(RRHazard::FitScale(Ring, LaunchRadius * 2.0f)));
	Ring->SetCastShadow(false);
	// Water only, like a fountain (user 2026-11-21: "the blowhole still looks bad just make it water only like a
	// fountain"): no gold ring, the column is sea water, splashes fall from its top.
	Ring->SetVisibility(false);
	if (UNiagaraSystem* FountainFx = RRFeedback::FindVfx(this, TEXT("Fountain")))
	{
		// Four jets packed into the pool make one dense fountain.
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector Off = I == 0 ? FVector(0, 0, 5.0f) : FVector(FMath::Cos(I * 2.1f) * 18.0f, FMath::Sin(I * 2.1f) * 18.0f, 5.0f);
			if (UNiagaraComponent* F = UNiagaraFunctionLibrary::SpawnSystemAttached(FountainFx, Root, NAME_None, Off, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false))
			{
				Fountains.Add(F);
			}
		}
	}
	Spout = RRHazard::AddPart(this, Root, TEXT("WaterJet"), TEXT("WaterJet"));
	Spout->SetCastShadow(false);
	Spout->SetVisibility(false);
	Clock = FMath::FRand() * IdleSeconds;
	// A pool of sea water in the vent (user 2026-11-21: "can we add water in blowhole instead" of the gold arrows).
	UStaticMeshComponent* Pool = RRHazard::AddPart(this, Root, TEXT("CannonBall"), TEXT("Sea"));
	Pool->SetCastShadow(false);
	const float PoolS = RRHazard::FitScale(Pool, LaunchRadius * 1.7f);
	Pool->SetWorldScale3D(FVector(PoolS, PoolS, PoolS * 0.06f));
	Pool->SetRelativeLocation(FVector(0, 0, 3.0f));
	Arrows.Add(Pool);
}

void ARRGeyser::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	FxClock -= DeltaSeconds;
	Age += DeltaSeconds;
	{
		// The pool churns: a little rise and fall, and spray keeps bubbling out of it.
		if (Arrows.Num() > 0 && Arrows[0]) { Arrows[0]->SetRelativeLocation(FVector(0, 0, 3.0f + 2.0f * FMath::Sin(Age * 6.0f))); }
		const APawn* Near = RRHazard::Player(this);
		if (Near && FVector::Dist2D(Near->GetActorLocation(), GetActorLocation()) < PromptDistance)
		{
			RRHazard::Prompt(this, TEXT("GeyserNear"), LOCTEXT("PGeyserNear", "BLOWHOLE  ·  STAND IN IT TO SHOOT UP"), GetActorLocation(), false);
		}
	}
	const float Cycle = IdleSeconds + WarnSeconds + BurstSeconds;
	if (Clock >= Cycle)
	{
		Clock -= Cycle;
		bLaunched = false;
		bHissed = false;
	}
	const FVector L = GetActorLocation();
	auto Column = [&](float H, float Radius)
	{
		// The jet mesh is 100 cm across and 100 cm tall, its base at the vent.
		Spout->SetVisibility(H > 5.0f);
		Spout->SetWorldScale3D(FVector(Radius / 50.0f, Radius / 50.0f, FMath::Max(H, 1.0f) / 100.0f));
		Spout->SetWorldLocation(L);
	};
	auto IdleColumn = [&](float H)
	{
		Column(H, LaunchRadius * 0.28f);
		for (UNiagaraComponent* F : Fountains) { F->SetRelativeLocation(FVector(F->GetRelativeLocation().X, F->GetRelativeLocation().Y, H * 0.85f)); F->SetWorldScale3D(FVector(0.8f)); }
		if (FxClock <= 0.0f)
		{
			FxClock = 0.2f;
			RRFeedback::Vfx(this, TEXT("Splash"), L + FVector(FMath::FRandRange(-15.f, 15.f), FMath::FRandRange(-15.f, 15.f), 6), FRotator(90, 0, 0), 0.35f);
		}
	};
	if (Clock < IdleSeconds)
	{
		IdleColumn(IdleSpoutHeight * (0.8f + 0.2f * FMath::Sin(Age * 9.0f)));
		if (FxClock <= 0.0f)
		{
			FxClock = 0.22f;
			RRFeedback::Vfx(this, TEXT("Splash"), L + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 8), FRotator(90, 0, 0), 0.4f);
		}
	}
	else if (Clock < IdleSeconds + WarnSeconds)
	{
		IdleColumn(IdleSpoutHeight * (1.3f + 0.4f * FMath::Sin(Age * 20.0f)));
		if (!bHissed)
		{
			bHissed = true;
			RRHazard::Sfx(this, TEXT("Geyser"), L, 0.45f, 1.3f);
		}
		if (FxClock <= 0.0f)
		{
			FxClock = 0.12f;
			RRFeedback::Vfx(this, TEXT("Splash"), L + FVector(0, 0, 8), FRotator(90, 0, 0), 0.5f);
		}
	}
	else
	{
		const float A = (Clock - IdleSeconds - WarnSeconds) / FMath::Max(BurstSeconds, 0.01f);
		const float H = SpoutHeight * FMath::Sin(FMath::Min(A * 1.6f, 1.0f) * HALF_PI) * (1.0f - FMath::Square(FMath::Max(0.0f, A - 0.6f) / 0.4f));
		Column(H, LaunchRadius * 0.5f);
		for (UNiagaraComponent* F : Fountains) { F->SetRelativeLocation(FVector(F->GetRelativeLocation().X, F->GetRelativeLocation().Y, FMath::Max(H, 10.0f) * 0.9f)); }
		for (UNiagaraComponent* F : Fountains) { F->SetWorldScale3D(FVector(1.0f + 0.7f * FMath::Clamp(H / FMath::Max(SpoutHeight, 1.0f), 0.0f, 1.0f))); }
		if (H > 40.0f && FxClock <= 0.0f)
		{
			FxClock = 0.05f; // a column of thrown water: spray all the way up the jet
			RRFeedback::Vfx(this, TEXT("Splash"), L + FVector(FMath::FRandRange(-12.f, 12.f), FMath::FRandRange(-12.f, 12.f), FMath::FRandRange(0.0f, H)), FRotator(90, 0, 0), 0.55f);
		}
		if (FxClock <= 0.0f && H > 40.0f)
		{
			FxClock = 0.1f; // water thrown off the top of the jet
			RRFeedback::Vfx(this, TEXT("Splash"), L + FVector(0, 0, H), FRotator(90, 0, 0), 1.0f);
		}
		if (SpoutMID)
		{
			SpoutMID->SetScalarParameterValue(TEXT("Opacity"), 0.75f * (1.0f - A * 0.5f));
		}
		if (!bLaunched)
		{
			bLaunched = true;
			RRHazard::Sfx(this, TEXT("Geyser"), L, 1.0f, 1.0f);
			RRFeedback::Vfx(this, TEXT("Splash"), L + FVector(0, 0, 20), FRotator(90, 0, 0), 1.6f);
		}
		APawn* P = RRHazard::Player(this);
		const FVector F = RRHazard::Feet(P);
		if (P && A < 0.5f && FVector::Dist2D(F, L) < LaunchRadius && F.Z - L.Z < 90.0f && F.Z - L.Z > -40.0f && P->GetVelocity().Z < LaunchSpeed * 0.5f)
		{
			if (IRRKnockable* K = Cast<IRRKnockable>(P))
			{
				K->RR_Launch(FVector(P->GetVelocity().X * 0.3f, P->GetVelocity().Y * 0.3f, LaunchSpeed));
				RRHazard::Prompt(this, TEXT("Geyser"), LOCTEXT("PGeyser", "BLOWHOLE  ·  RIDE IT UP"), L, false);
				UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Geyser launched the player"));
			}
		}
	}
}

// ------------------------------------------------------------------ crab
ARRCrab::ARRCrab()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Tags.Add(TEXT("RR.Crab"));
}

void ARRCrab::Setup(const FVector& InEnd)
{
	A = GetActorLocation();
	B = FVector(InEnd.X, InEnd.Y, A.Z);
	Body = RRHazard::AddPart(this, Root, TEXT("Crab"), TEXT("Crab"));
	Body->SetRelativeScale3D(FVector(Size / 95.0f)); // the generated crab is 95 cm across the claws
	Body->SetCastShadow(true);
	Shell = NewObject<UBoxComponent>(this);
	Shell->SetupAttachment(Root);
	Shell->SetBoxExtent(FVector(30.0f, 46.0f, 20.0f) * (Size / 95.0f));
	Shell->SetRelativeLocation(FVector(0.0f, 0.0f, 22.0f * (Size / 95.0f)));
	Shell->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Shell->SetCollisionObjectType(ECC_WorldDynamic);
	Shell->SetCollisionResponseToAllChannels(ECR_Ignore);
	Shell->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Shell->SetCanEverAffectNavigation(false);
	Shell->RegisterComponent();
	AddInstanceComponent(Shell);
	T = FMath::FRand();
}

void ARRCrab::RR_GetJumpHazards(TArray<FVector4>& Out) const
{
	if (!bFlipped)
	{
		Out.Add(FVector4(GetActorLocation(), ContactRadius));
	}
}

void ARRCrab::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	if (!Body)
	{
		return;
	}
	if (bFlipped)
	{
		if (FlipClock >= 0.0f)
		{
			FlipClock += DeltaSeconds;
			const float K = FMath::Clamp(FlipClock / 0.35f, 0.0f, 1.0f);
			Body->SetRelativeLocationAndRotation(FVector(0, 0, 60.0f * FMath::Sin(K * PI) + 12.0f * K), FRotator(0.0f, 0.0f, 180.0f * K));
			if (FlipClock > 4.0f)
			{
				// Scuttles off into the sand.
				Body->SetRelativeLocation(FVector(0, 0, 12.0f - (FlipClock - 4.0f) * 40.0f));
				if (FlipClock > 5.0f)
				{
					Body->SetVisibility(false);
					FlipClock = -1.0f;
				}
			}
		}
		return;
	}
	const float Len = FMath::Max(FVector::Dist2D(A, B), 1.0f);
	if (Pause > 0.0f)
	{
		Pause -= DeltaSeconds;
	}
	else
	{
		T += Dir * Speed * DeltaSeconds / Len;
		if (T >= 1.0f || T <= 0.0f)
		{
			T = FMath::Clamp(T, 0.0f, 1.0f);
			Dir = -Dir;
			Pause = EndPause;
			RRHazard::Sfx(this, TEXT("Crab"), GetActorLocation(), 0.18f, FMath::FRandRange(0.9f, 1.2f), 900.0f);
		}
	}
	FVector L = FMath::Lerp(A, B, T);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(RRCrab), false, this);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, L + FVector(0, 0, 300), L - FVector(0, 0, 400), FCollisionObjectQueryParams(ECC_WorldStatic), Q))
	{
		L.Z = Hit.ImpactPoint.Z;
	}
	const FVector Move = (B - A).GetSafeNormal2D();
	// Crabs walk sideways: face across the patrol line, waddle as they go.
	const float Walk = Pause > 0.0f ? 0.0f : 1.0f;
	SetActorLocationAndRotation(L, FRotator(0.0f, Move.Rotation().Yaw + 90.0f, 0.0f));
	Body->SetRelativeLocationAndRotation(FVector(0, 0, 3.0f * FMath::Abs(FMath::Sin(Time * 14.0f)) * Walk),
		FRotator(0.0f, 8.0f * FMath::Sin(Time * 3.0f) * (1.0f - Walk), 6.0f * FMath::Sin(Time * 14.0f) * Walk));

	Cooldown = FMath::Max(0.0f, Cooldown - DeltaSeconds);
	if (!RRHazard::IsActive(this))
	{
		return;
	}
	APawn* P = RRHazard::Player(this);
	if (!P)
	{
		return;
	}
	const FVector F = RRHazard::Feet(P);
	const float D = FVector::Dist2D(F, L);
	const float Above = F.Z - L.Z;
	IRRKnockable* K = Cast<IRRKnockable>(P);
	if (D < StompRadius && Above > 18.0f && Above < 110.0f && P->GetVelocity().Z < -50.0f)
	{
		bFlipped = true;
		FlipClock = 0.0f;
		if (Shell) { Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		if (K)
		{
			K->RR_Launch(FVector(P->GetVelocity().X * 0.3f, P->GetVelocity().Y * 0.3f, StompBounce));
		}
		RRHazard::Sfx(this, TEXT("Crab"), L, 0.4f, 0.8f);
		RRHazard::Sfx(this, TEXT("Coin"), L, 0.9f, 1.0f);
		RRFeedback::Vfx(this, TEXT("Sparkle"), L + FVector(0, 0, 60), FRotator::ZeroRotator, 1.0f);
		RRFeedback::Vfx(this, TEXT("Dust"), L, FRotator::ZeroRotator, 0.8f);
		RRHazard::AddCoin(this, L);
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Crab stomped"));
		return;
	}
	if (D < ContactRadius && Above < 45.0f && Cooldown <= 0.0f)
	{
		Cooldown = 1.4f;
		if (K)
		{
			const FVector Away = (F - L).GetSafeNormal2D(UE_SMALL_NUMBER, -P->GetActorForwardVector());
			K->RR_Knockback(Away * Knockback + FVector(0, 0, KnockUp), Stun);
		}
		RRHazard::Sfx(this, TEXT("Hit"), L);
		RRHazard::Sfx(this, TEXT("Crab"), L, 0.4f, 1.3f);
		RRHazard::Hit(this, F);
		RRHazard::Prompt(this, TEXT("Crab"), LOCTEXT("PCrab", "CRAB  ·  JUMP ON IT FOR A DOUBLOON"), L, true);
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Crab pinched the player"));
	}
}

// ------------------------------------------------------------------ barrel roller
ARRBarrelRoller::ARRBarrelRoller()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Tags.Add(TEXT("RR.Roller"));
}

void ARRBarrelRoller::Setup(const FVector& InEnd)
{
	Start = GetActorLocation();
	End = FVector(InEnd.X, InEnd.Y, Start.Z);
	for (int32 I = 0; I < PoolSize; ++I)
	{
		FRoll R;
		R.Mesh = RRHazard::AddPart(this, RootComponent, TEXT("Barrel"), NAME_None);
		const float S = RRHazard::FitScale(R.Mesh, Diameter);
		R.Mesh->SetWorldScale3D(FVector(S));
		R.Mesh->SetVisibility(false);
		R.Mesh->SetCastShadow(true);
		if (const UStaticMesh* M = R.Mesh->GetStaticMesh())
		{
			AxisOffset = M->GetBounds().Origin.Z * S; // barrel pivot at its base: spin about the middle
		}
		Meshes.Add(R.Mesh);
		Rolls.Add(R);
	}
	Radius = Diameter * 0.5f;
}

void ARRBarrelRoller::RR_GetJumpHazards(TArray<FVector4>& Out) const
{
	for (const FRoll& R : Rolls)
	{
		if (R.bLive && !R.bInSea)
		{
			Out.Add(FVector4(R.Centre - FVector(0, 0, Radius), Radius + 110.0f)); // rolling at you: jump earlier
		}
	}
}

void ARRBarrelRoller::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APawn* P = RRHazard::Player(this);
	const bool bAwake = P && RRHazard::IsActive(this) && FVector::Dist2D(P->GetActorLocation(), (Start + End) * 0.5f) < WakeDistance;
	const FVector Dir = (End - Start).GetSafeNormal2D();
	const FVector Side = FVector(-Dir.Y, Dir.X, 0.0f);
	const float Len = FVector::Dist2D(Start, End);
	Clock -= DeltaSeconds;
	Cooldown = FMath::Max(0.0f, Cooldown - DeltaSeconds);
	// Only roll at a player below the release point (never drop a barrel on top of them at the cliff top).
	const bool bBelow = P && FVector::DotProduct(P->GetActorLocation() - Start, Dir) > 350.0f;
	if (bAwake && bBelow && Clock <= 0.0f)
	{
		Clock = Interval;
		for (FRoll& R : Rolls)
		{
			if (!R.bLive)
			{
				R.bLive = true;
				R.bInSea = false;
				R.SeaClock = 0.0f;
				R.Dist = 0.0f;
				R.Lane = FMath::FRandRange(-LaneHalfWidth, LaneHalfWidth);
				R.Mesh->SetVisibility(true);
				RRHazard::Prompt(this, TEXT("Roller"), LOCTEXT("PRoller", "BARRELS  ·  JUMP THEM"), Start, true);
				break;
			}
		}
	}
	const FQuat Face = FQuat(FRotator(0.0f, Dir.Rotation().Yaw, 0.0f));
	for (FRoll& R : Rolls)
	{
		if (!R.bLive)
		{
			continue;
		}
		const float SeaSlow = R.bInSea ? FMath::Max(0.0f, 1.0f - R.SeaClock * 0.8f) : 1.0f;
		R.Dist += Speed * SeaSlow * DeltaSeconds;
		R.Spin += Speed * SeaSlow * DeltaSeconds / FMath::Max(Radius, 1.0f);
		FVector L = Start + Dir * R.Dist + Side * R.Lane;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(RRRoll), false, this);
		if (GetWorld()->LineTraceSingleByObjectType(Hit, L + FVector(0, 0, 600), L - FVector(0, 0, 800), FCollisionObjectQueryParams(ECC_WorldStatic), Q))
		{
			L.Z = Hit.ImpactPoint.Z;
		}
		const float Tide = RRHazard::TideZ(this);
		if (!R.bInSea && L.Z < Tide - Radius * 0.6f)
		{
			R.bInSea = true;
			R.SeaClock = 0.0f;
			RRFeedback::Vfx(this, TEXT("Splash"), FVector(L.X, L.Y, Tide + 5.0f), FRotator(90, 0, 0), 1.3f);
			RRHazard::Sfx(this, TEXT("Splash"), FVector(L.X, L.Y, Tide), 0.7f, FMath::FRandRange(0.9f, 1.1f), 2200.0f);
		}
		if (R.bInSea)
		{
			// Afloat on the swell, then it slowly fills and sinks out of sight.
			R.SeaClock += DeltaSeconds;
			const float Sink = FMath::Max(0.0f, R.SeaClock - 1.8f) * 55.0f;
			L.Z = Tide + RRHazard::WaveZ(this, L.X, L.Y) - Radius * 0.55f - Sink;
		}
		R.Centre = L + FVector(0, 0, Radius);
		// Lying on its side, axis across the slope, spinning as it rolls down.
		const FQuat Q2 = Face * FQuat(FVector::YAxisVector, R.Spin) * FQuat(FVector::XAxisVector, HALF_PI);
		R.Mesh->SetWorldLocationAndRotation(R.Centre - Q2.RotateVector(FVector(0, 0, AxisOffset)), Q2);
		R.SoundClock -= DeltaSeconds;
		if (R.SoundClock <= 0.0f)
		{
			R.SoundClock = 0.42f;
			RRHazard::Sfx(this, TEXT("Roll"), R.Centre, 0.35f, FMath::FRandRange(0.85f, 1.1f));
		}
		if (R.bInSea)
		{
			if (R.SeaClock > 4.0f)
			{
				R.bLive = false;
				R.Mesh->SetVisibility(false);
			}
			continue;
		}
		if (P && Cooldown <= 0.0f && FVector::Dist(P->GetActorLocation() - FVector(0, 0, 40), R.Centre) < Radius + 45.0f && RRHazard::Feet(P).Z < R.Centre.Z + Radius * 0.6f)
		{
			Cooldown = 0.9f;
			if (IRRKnockable* K = Cast<IRRKnockable>(P))
			{
				K->RR_Knockback(Dir * Knockback + FVector(0, 0, KnockUp), Stun);
			}
			RRHazard::Sfx(this, TEXT("Hit"), R.Centre);
			RRHazard::Hit(this, R.Centre);
			UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Rolling barrel hit the player"));
		}
		if (R.Dist >= Len)
		{
			R.bLive = false;
			R.Mesh->SetVisibility(false);
			RRFeedback::Vfx(this, TEXT("Splinters"), R.Centre, FRotator(90, 0, 0), 1.2f);
			RRFeedback::Vfx(this, TEXT("Dust"), L, FRotator::ZeroRotator, 1.0f);
			RRHazard::Sfx(this, TEXT("Smash"), R.Centre, 0.5f, 1.2f);
		}
	}
}

// ------------------------------------------------------------------ doubloon
ARRDoubloon::ARRDoubloon()
{
	PrimaryActorTick.bCanEverTick = true;
	Coin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Coin"));
	RootComponent = Coin;
	Coin->SetMobility(EComponentMobility::Movable);
	Coin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Coin->SetCastShadow(false);
	Tags.Add(TEXT("RR.Coin"));
}

void ARRDoubloon::BeginPlay()
{
	Super::BeginPlay();
	Coin->SetStaticMesh(RRFeedback::FindMesh(this, TEXT("Doubloon")));
	if (UMaterialInterface* M = RRFeedback::FindMaterial(this, TEXT("Doubloon")))
	{
		Coin->SetMaterial(0, M);
	}
	Coin->SetWorldScale3D(FVector(Size / 46.0f)); // the generated coin is 46 cm across (readable at chase distance)
	Base = GetActorLocation();
	Time = FMath::FRand() * 3.0f;
}

void ARRDoubloon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	const FVector Rest = Base + FVector(0, 0, (bRideTide ? RRHazard::TideZ(this) : 0.0f) + 10.0f * FMath::Sin(Time * 2.2f));
	if (Taken >= 0.0f)
	{
		Taken += DeltaSeconds;
		const float K = FMath::Clamp(Taken / 0.35f, 0.0f, 1.0f);
		Coin->SetWorldLocationAndRotation(Rest + FVector(0, 0, 120.0f * K), FRotator(0.0f, Time * 900.0f, 0.0f));
		Coin->SetWorldScale3D(FVector(Size / 46.0f * (1.0f + 0.6f * K) * (1.0f - K * K)));
		if (K >= 1.0f)
		{
			SetActorTickEnabled(false);
			Coin->SetVisibility(false);
		}
		return;
	}
	Coin->SetWorldLocationAndRotation(Rest, FRotator(0.0f, Time * 160.0f, 0.0f));
	const APawn* P = RRHazard::Player(this);
	if (P && RRHazard::IsActive(this) && FVector::Dist(P->GetActorLocation(), Rest) < PickupRadius)
	{
		Taken = 0.0f;
		RRHazard::Sfx(this, TEXT("Coin"), Rest, 0.9f, FMath::FRandRange(0.97f, 1.06f));
		RRFeedback::Vfx(this, TEXT("Sparkle"), Rest, FRotator::ZeroRotator, 0.7f);
		RRHazard::AddCoin(this, Rest);
	}
}

#undef LOCTEXT_NAMESPACE

// ------------------------------------------------------------------ drifter (visual floater)
ARRDrifter::ARRDrifter()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	Body->SetReceivesDecals(false);
}

void ARRDrifter::Setup(UStaticMesh* Mesh, UMaterialInterface* Material, const FVector& Scale, float InAmp)
{
	Body->SetStaticMesh(Mesh);
	if (Material) { Body->SetMaterial(0, Material); }
	Body->SetWorldScale3D(Scale);
	Amp = InAmp;
	TiltScale = InAmp;
	Base = GetActorLocation();
	Yaw0 = GetActorRotation().Yaw;
	Phase = FMath::FRand() * 10.0f;
}

void ARRDrifter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Phase += DeltaSeconds;
	const float Z = RRHazard::WaveZ(this, Base.X, Base.Y);
	const float Dx = RRHazard::WaveZ(this, Base.X + 60.0f, Base.Y) - Z;
	const float Dy = RRHazard::WaveZ(this, Base.X, Base.Y + 60.0f) - Z;
	const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Dx, 60.0f)) * TiltScale;
	const float Roll = FMath::RadiansToDegrees(FMath::Atan2(Dy, 60.0f)) * TiltScale;
	SetActorLocationAndRotation(FVector(Base.X, Base.Y, Base.Z + RRHazard::TideZ(this) + Z * Amp),
		FRotator(-Pitch, Yaw0 + 3.0f * FMath::Sin(Phase * 0.21f), Roll));
}

// ------------------------------------------------------------------ flock (gulls overhead)
ARRFlock::ARRFlock()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARRFlock::Setup(int32 Count, float InRadius, float InHeight)
{
	Radius = InRadius;
	Height = InHeight;
	for (int32 I = 0; I < Count; ++I)
	{
		FBird B;
		B.Body = RRHazard::AddPart(this, RootComponent, TEXT("GullBody"), TEXT("GullBody"));
		B.WingL = RRHazard::AddPart(this, B.Body, TEXT("GullWing"), TEXT("Gull"));
		B.WingR = RRHazard::AddPart(this, B.Body, TEXT("GullWing"), TEXT("Gull"));
		B.WingL->SetRelativeLocation(FVector(4.0f, -6.0f, 6.0f));
		B.WingR->SetRelativeLocation(FVector(4.0f, 6.0f, 6.0f));
		B.WingR->SetRelativeScale3D(FVector(1.0f, -1.0f, 1.0f));
		for (UStaticMeshComponent* C : { B.Body.Get(), B.WingL.Get(), B.WingR.Get() }) { C->SetCastShadow(false); Parts.Add(C); }
		B.Body->SetWorldScale3D(FVector(GullScale));
		B.Phase = UE_TWO_PI * I / FMath::Max(Count, 1) + FMath::FRandRange(-0.4f, 0.4f);
		B.RadiusMul = FMath::FRandRange(0.75f, 1.2f);
		B.Lift = FMath::FRandRange(-120.0f, 160.0f);
		Birds.Add(B);
	}
}

void ARRFlock::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	const FVector C = GetActorLocation();
	for (FBird& B : Birds)
	{
		const float R = Radius * B.RadiusMul;
		const float Ang = B.Phase + Time * Speed / FMath::Max(R, 1.0f);
		const FVector Pos = C + FVector(FMath::Cos(Ang) * R, FMath::Sin(Ang) * R, Height + B.Lift + 60.0f * FMath::Sin(Time * 0.7f + B.Phase));
		const FVector Tangent(-FMath::Sin(Ang), FMath::Cos(Ang), 0.0f);
		B.Body->SetWorldLocationAndRotation(Pos, FRotator(0.0f, Tangent.Rotation().Yaw, -18.0f));
		const float Flap = 28.0f * FMath::Sin(Time * 7.0f + B.Phase * 3.0f) * (0.5f + 0.5f * FMath::Sin(Time * 0.9f + B.Phase));
		B.WingL->SetRelativeRotation(FRotator(0.0f, 0.0f, Flap));
		B.WingR->SetRelativeRotation(FRotator(0.0f, 0.0f, -Flap));
	}
}

