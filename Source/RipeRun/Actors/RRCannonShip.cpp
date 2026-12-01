// Copyright Ripe Run. All Rights Reserved.

#include "Actors/RRCannonShip.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Data/RRMatchConfig.h"
#include "Feedback/RRFeedback.h"
#include "Framework/RREventSubsystem.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "RipeRun.h"

#define LOCTEXT_NAMESPACE "RipeRun"

ARRCannonShip::ARRCannonShip()
{
	PrimaryActorTick.bCanEverTick = true;
	Hull = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	RootComponent = Hull;
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hull->SetCastShadow(true);
	HullMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/RipeRun/Meshes/PirateKit/Ship_Large/StaticMeshes/Ship_Large.Ship_Large")));
	Tags.Add(TEXT("RR.CannonShip"));
}

void ARRCannonShip::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* M = HullMesh.LoadSynchronous())
	{
		Hull->SetStaticMesh(M);
	}
	SetActorScale3D(FVector(HullScale));
	BaseLocation = GetActorLocation();
	// Warm-up: register every mesh/material/effect that otherwise first appears mid-play (ice, smoke, fire, rings, splats),
	// out of sight under the island, so their meshes finish building and their PSOs precache before GO (no mid-run stutter).
	if (bWarmup)
	{
		const FVector Hidden(0.0f, 0.0f, -1500.0f);
		const TPair<const TCHAR*, const TCHAR*> Pairs[] = {
			{TEXT("Ice"), TEXT("Ice")}, {TEXT("IceBlock"), TEXT("Ice")}, {TEXT("CannonBall"), TEXT("CannonBall")},
			{TEXT("CannonBall"), TEXT("Smoke")}, {TEXT("CannonBall"), TEXT("Fire")}, {TEXT("Ring"), TEXT("RingDanger")},
			{TEXT("Ring"), TEXT("RingGold")}, {TEXT("Splat"), TEXT("Splat_Spring")}, {TEXT("Splat"), TEXT("Splat_Frost")},
			{TEXT("Splat"), TEXT("Splat_Wing")}, {TEXT("Splat"), TEXT("Splat_Iron")}, {TEXT("Splat"), TEXT("Splat_Golden")},
			{TEXT("GullWing"), TEXT("Gull")}, {TEXT("GullBody"), TEXT("GullBody")}, {TEXT("CannonBall"), TEXT("Spray")},
			{TEXT("Barrel"), TEXT("")}, {TEXT("BridgePlank"), TEXT("SignWood")}, {TEXT("Crab"), TEXT("Crab")}, {TEXT("Doubloon"), TEXT("Doubloon")},
			{TEXT("TrapJaw"), TEXT("TrapMetal")} };
		for (const auto& P : Pairs)
		{
			UStaticMesh* M = RRFeedback::FindMesh(this, P.Key);
			UMaterialInterface* Mat = P.Value[0] ? RRFeedback::FindMaterial(this, P.Value) : nullptr;
			if (!M)
			{
				continue;
			}
			UStaticMeshComponent* W = NewObject<UStaticMeshComponent>(this);
			W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			W->SetCastShadow(false);
			W->SetUsingAbsoluteLocation(true);
			W->SetupAttachment(Hull);
			W->SetStaticMesh(M);
			if (Mat) { W->CreateDynamicMaterialInstance(0, Mat); }
			W->RegisterComponent();
			W->SetWorldLocation(Hidden);
			Warmups.Add(W);
		}
		for (const TCHAR* Fx : { TEXT("Dust"), TEXT("Splinters"), TEXT("Leaves"), TEXT("Splash"), TEXT("Frost"), TEXT("Juice"), TEXT("Sparkle"), TEXT("Feathers") })
		{
			RRFeedback::Vfx(this, Fx, Hidden, FRotator::ZeroRotator, 0.1f);
		}
		Flash(Hidden, 1.0f);
		// The danger decal compiles on first use (a placeholder square showed until then): draw one hidden under the
		// island during the start screen so its shader is ready before the first cannon ring.
		if (UMaterialInterface* DM = RRFeedback::FindMaterial(this, TEXT("DangerDecal")))
		{
			UDecalComponent* WD = NewObject<UDecalComponent>(this);
			WD->SetupAttachment(Hull);
			WD->SetUsingAbsoluteLocation(true);
			WD->SetUsingAbsoluteRotation(true);
			WD->DecalSize = FVector(50.0f, 50.0f, 50.0f);
			WD->SetDecalMaterial(UMaterialInstanceDynamic::Create(DM, this));
			WD->RegisterComponent();
			WD->SetWorldLocationAndRotation(FVector(700.0f, 0.0f, -60.0f), FRotator(-90.0f, 0.0f, 0.0f));
			WarmupDecal = WD;
		}
	}
	if (const URRMatchConfig* C = URRMatchConfig::Get(this))
	{
		Clock = C->CannonFirstDelay;
	}
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnEaten.AddDynamic(this, &ARRCannonShip::HandleEaten);
	}
}

void ARRCannonShip::HandleEaten(ERRFruitType Type, ERRRipeBand Band, FVector Location, float Duration)
{
	if (const URRMatchConfig* C = URRMatchConfig::Get(this))
	{
		QuietLeft = C->CannonQuietAfterEat; // the player's power moment is theirs
	}
}

void ARRCannonShip::RR_GetDangers(TArray<FVector4>& Out) const
{
	const URRMatchConfig* C = URRMatchConfig::Get(this);
	for (const FRRCannonShot& S : Shots)
	{
		Out.Add(FVector4(S.Target.X, S.Target.Y, S.Target.Z, C ? C->CannonRadius : 200.0f));
	}
}

bool ARRCannonShip::IsBroadLand(const FVector& Point, float TideZ) const
{
	const URRMatchConfig* C = URRMatchConfig::Get(this);
	const float R = C ? C->CannonLandCheckRadius : 260.0f;
	const float MinZ = TideZ + (C ? C->CannonLandMinHeight : 60.0f);
	const FVector Probes[] = { FVector::ZeroVector, FVector(R, 0, 0), FVector(-R, 0, 0), FVector(0, R, 0), FVector(0, -R, 0) };
	FCollisionQueryParams Q(SCENE_QUERY_STAT(RRCannon), false);
	float CentreZ = 0.0f;
	bool bFirst = true;
	for (const FVector& O : Probes)
	{
		FHitResult Hit;
		const FVector P = Point + O;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, P + FVector(0, 0, 800), P - FVector(0, 0, 600), FCollisionObjectQueryParams(ECC_WorldStatic), Q) || Hit.ImpactPoint.Z < MinZ)
		{
			return false;
		}
		if (bFirst)
		{
			CentreZ = Hit.ImpactPoint.Z;
			bFirst = false;
		}
		else if (FMath::Abs(Hit.ImpactPoint.Z - CentreZ) > (C ? C->CannonFlatTolerance : 70.0f))
		{
			return false; // a slope: the flat ring would float
		}
	}
	return true;
}

bool ARRCannonShip::PickTarget(const APawn* Pawn, FVector& OutTarget) const
{
	const URRMatchConfig* C = URRMatchConfig::Get(this);
	const IRRMatchInfo* Match = Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode());
	if (!C || !Match)
	{
		return false;
	}
	const FVector V = Pawn->GetVelocity() * FVector(1, 1, 0);
	const FVector2D Off = FMath::RandPointInCircle(C->CannonSpread);
	FVector Aim = Pawn->GetActorLocation() + V * C->CannonLead + FVector(Off.X, Off.Y, 0.0f);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(RRCannonAim), false, Pawn);
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, Aim + FVector(0, 0, 800), Aim - FVector(0, 0, 600), FCollisionObjectQueryParams(ECC_WorldStatic), Q))
	{
		return false;
	}
	if (!IsBroadLand(Hit.ImpactPoint, Match->RR_TideZ()) || !IsBroadLand(Pawn->GetActorLocation() - FVector(0, 0, 90), Match->RR_TideZ()))
	{
		return false; // never shell a neck, a beach, the ice or a run-up: the dodge must always have room
	}
	OutTarget = Hit.ImpactPoint;
	return true;
}

void ARRCannonShip::Fire(const FVector& Target)
{
	FRRCannonShot S;
	// Fire from the hull side that faces the target (not the deck centre), so the flash and smoke read as a broadside.
	const FVector ToTarget = ((Target - GetActorLocation()) * FVector(1, 1, 0)).GetSafeNormal();
	S.From = Hull->Bounds.Origin * FVector(1, 1, 0) + FVector(0, 0, GetActorLocation().Z + MuzzleHeight) + ToTarget * MuzzleSideOut;
	S.Target = Target;
	S.Spin = FRotator(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), 1.0f) * BallSpinDegPerSec;
	RecoilSign = FVector::DotProduct(GetActorRightVector(), ToTarget) >= 0.0f ? -1.0f : 1.0f;
	Recoil = RecoilDegrees;
	const URRMatchConfig* C = URRMatchConfig::Get(this);
	// The warning is a decal projected straight down onto the sand: it hugs slopes instead of a flat disc clipping
	// into them, and one decal carries both the ring and the growing fill (user 2026-11-16).
	{
		const float R = C ? C->CannonRadius : 200.0f;
		S.Decal = NewObject<UDecalComponent>(this);
		S.Decal->SetupAttachment(Hull);
		S.Decal->SetUsingAbsoluteLocation(true);
		S.Decal->SetUsingAbsoluteRotation(true);
		S.Decal->SetUsingAbsoluteScale(true);
		S.Decal->DecalSize = FVector(DecalDepth, R, R);
		S.Decal->SortOrder = 10;
		S.Decal->RegisterComponent();
		if (UMaterialInterface* M = RRFeedback::FindMaterial(this, TEXT("DangerDecal")))
		{
			S.DecalMID = UMaterialInstanceDynamic::Create(M, this);
			S.Decal->SetDecalMaterial(S.DecalMID);
		}
		S.Decal->SetWorldLocationAndRotation(Target, FRotator(-90.0f, 0.0f, 0.0f));
	}
	S.Ball = NewObject<UStaticMeshComponent>(this);
	S.Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	S.Ball->SetUsingAbsoluteLocation(true);
	S.Ball->SetUsingAbsoluteScale(true);
	S.Ball->SetupAttachment(Hull);
	S.Ball->RegisterComponent();
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("CannonBall"))) { S.Ball->SetStaticMesh(M); }
	if (UMaterialInterface* M = RRFeedback::FindMaterial(this, TEXT("CannonBall"))) { S.Ball->SetMaterial(0, M); }
	S.Ball->SetWorldLocation(S.From);
	S.Ball->SetWorldScale3D(FVector(BallScale));
	Shots.Add(S);
	++Volleys;
	RRFeedback::Sound(this, TEXT("CannonBoom"), S.From, 1.0f, FMath::FRandRange(0.92f, 1.06f));
	Puff(S.From + ToTarget * 40.0f, ToTarget * PuffSpeed * 0.6f, FireBall, true);
	Burst(S.From + ToTarget * 60.0f, ToTarget, MuzzleSmokePuffs, MuzzleSmoke, 0.45f);
	RRFeedback::Vfx(this, TEXT("Splash"), FVector(S.From.X, S.From.Y, GetActorLocation().Z) + ToTarget * 120.0f, ToTarget.Rotation(), 1.6f);
	Flash(S.From + ToTarget * 60.0f, MuzzleFlashIntensity);
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->PromptOnce(TEXT("FirstCannon"), LOCTEXT("PromptCannon", "CANNON FIRE  ·  GET OUT OF THE RING"), Target + FVector(0, 0, 160), true);
	}
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Cannon volley %d at %s"), Volleys, *Target.ToString());
}

void ARRCannonShip::Flash(const FVector& Where, float Intensity)
{
	FRRCannonFlash F;
	F.Light = NewObject<UPointLightComponent>(this);
	F.Light->SetupAttachment(Hull);
	F.Light->SetUsingAbsoluteLocation(true);
	F.Light->SetIntensityUnits(ELightUnits::Candelas);
	F.Light->SetLightColor(FlashColor);
	F.Light->SetAttenuationRadius(FlashRadius);
	F.Light->SetCastShadows(false);
	F.Light->bAffectTranslucentLighting = false; // the smoke puffs are translucent: a flash inside them blew them out to white discs
	F.Light->RegisterComponent();
	F.Light->SetWorldLocation(Where);
	F.Light->SetIntensity(Intensity);
	F.Peak = Intensity;
	F.Life = FlashSeconds;
	Flashes.Add(F);
}

void ARRCannonShip::Puff(const FVector& Where, const FVector& Velocity, const FVector& Size, bool bFire, const FLinearColor* Tint)
{
	UStaticMesh* Sphere = RRFeedback::FindMesh(this, TEXT("CannonBall"));
	UMaterialInterface* Mat = RRFeedback::FindMaterial(this, bFire ? TEXT("Fire") : TEXT("Smoke"));
	if (!Sphere || !Mat)
	{
		return;
	}
	FRRCannonPuff P;
	P.Mesh = NewObject<UStaticMeshComponent>(this);
	P.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P.Mesh->SetCastShadow(false);
	P.Mesh->SetUsingAbsoluteLocation(true);
	P.Mesh->SetUsingAbsoluteRotation(true);
	P.Mesh->SetUsingAbsoluteScale(true);
	P.Mesh->SetupAttachment(Hull);
	P.Mesh->SetStaticMesh(Sphere);
	P.Mesh->RegisterComponent();
	P.MID = P.Mesh->CreateDynamicMaterialInstance(0, Mat);
	if (P.MID && Tint) { P.MID->SetVectorParameterValue(TEXT("Color"), *Tint); }
	P.Peak = bFire ? FireOpacity : SmokeOpacity;
	P.Mesh->SetWorldLocationAndRotation(Where, FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f));
	P.R0 = Size.X;
	P.R1 = Size.Y;
	P.Life = FMath::Max(Size.Z, 0.05f);
	P.Velocity = Velocity;
	Puffs.Add(P);
	TickPuffs(0.0f);
}

void ARRCannonShip::Burst(const FVector& Where, const FVector& Dir, int32 Count, const FVector& Size, float Spread, const FLinearColor* Tint)
{
	for (int32 K = 0; K < Count; ++K)
	{
		const FVector V = (Dir + FMath::VRand() * Spread).GetSafeNormal() * PuffSpeed * FMath::FRandRange(0.5f, 1.0f);
		Puff(Where + FMath::VRand() * Size.X * 0.5f, V, Size * FVector(FMath::FRandRange(0.8f, 1.2f), FMath::FRandRange(0.8f, 1.2f), FMath::FRandRange(0.8f, 1.15f)), false, Tint);
	}
}

void ARRCannonShip::TickPuffs(float DeltaSeconds)
{
	const float MeshR = [this]()
	{
		const UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("CannonBall"));
		return M ? FMath::Max(M->GetBounds().SphereRadius, 1.0f) : 50.0f;
	}();
	for (int32 I = Puffs.Num() - 1; I >= 0; --I)
	{
		FRRCannonPuff& P = Puffs[I];
		P.Age += DeltaSeconds;
		const float T = FMath::Clamp(P.Age / P.Life, 0.0f, 1.0f);
		if (T >= 1.0f || !P.Mesh)
		{
			if (P.Mesh) { P.Mesh->DestroyComponent(); }
			Puffs.RemoveAt(I);
			continue;
		}
		P.Velocity *= FMath::Exp(-PuffDrag * DeltaSeconds);
		P.Velocity.Z += PuffRise * DeltaSeconds;
		P.Mesh->SetWorldLocation(P.Mesh->GetComponentLocation() + P.Velocity * DeltaSeconds);
		const float Grow = 1.0f - FMath::Pow(1.0f - T, 3.0f);
		P.Mesh->SetWorldScale3D(FVector(FMath::Lerp(P.R0, P.R1, Grow) / MeshR));
		if (P.MID)
		{
			P.MID->SetScalarParameterValue(TEXT("Opacity"), P.Peak * FMath::Min(T / 0.08f, 1.0f) * (1.0f - T));
		}
	}
}

void ARRCannonShip::Impact(const FRRCannonShot& S)
{
	const URRMatchConfig* C = URRMatchConfig::Get(this);
	const float Radius = C ? C->CannonRadius : 200.0f;
	Puff(S.Target + FVector(0, 0, 50), FVector(0, 0, PuffRise), FireBall, true);
	Puff(S.Target + FVector(0, 0, 90), FVector(0, 0, PuffRise * 2.0f), FireBall * FVector(0.8f, 0.8f, 1.3f), true);
	Burst(S.Target + FVector(0, 0, 60), FVector::UpVector, ImpactSmokePuffs, ImpactSmoke, 1.0f);
	Burst(S.Target + FVector(0, 0, 30), FVector::UpVector, ImpactSandPuffs, ImpactSand, 1.6f, &SandColor);
	RRFeedback::Vfx(this, TEXT("Dust"), S.Target, FRotator::ZeroRotator, 3.0f);
	RRFeedback::Vfx(this, TEXT("Splinters"), S.Target, FRotator(90.0f, 0.0f, 0.0f), 2.0f);
	RRFeedback::Vfx(this, TEXT("Leaves"), S.Target + FVector(0, 0, 40), FRotator::ZeroRotator, 1.4f);
	RRFeedback::Sound(this, TEXT("CannonBlast"), S.Target, 1.0f, FMath::FRandRange(0.94f, 1.05f));
	Flash(S.Target + FVector(0, 0, 120), ImpactFlashIntensity);
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnCannonImpact.Broadcast(S.Target, Radius);
	}
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* P = PC ? PC->GetPawn() : nullptr;
	if (!P || !C)
	{
		return;
	}
	const FVector To = (P->GetActorLocation() - S.Target) * FVector(1, 1, 0);
	const float Height = P->GetActorLocation().Z - 90.0f - S.Target.Z;
	if (To.Size() <= Radius && Height < C->CannonHitHeight)
	{
		if (IRRKnockable* K = Cast<IRRKnockable>(P))
		{
			const FVector Dir = To.IsNearlyZero() ? -P->GetActorForwardVector() : To.GetSafeNormal();
			K->RR_Knockback(Dir * C->CannonKnockback + FVector(0, 0, C->CannonKnockUp), C->CannonStun);
			UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Cannon HIT the player"));
			if (URREventSubsystem* HE = URREventSubsystem::Get(this))
			{
				HE->OnPlayerHit.Broadcast(P->GetActorLocation(), 1.0f);
			}
		}
	}
	else
	{
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Cannon near miss at %.0f cm"), To.Size());
	}
}

void ARRCannonShip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	// QA: -RRPuffTest drops smoke, fire and sand puffs in front of the opening camera every 2 s.
	static const bool bPuffTest = FParse::Param(FCommandLine::Get(), TEXT("RRPuffTest"));
	if (bPuffTest && FMath::Fmod(Time, 2.0f) < DeltaSeconds)
	{
		Puff(FVector(450, -220, 180), FVector::ZeroVector, ImpactSmoke, false);
		Puff(FVector(450, 0, 180), FVector::ZeroVector, FireBall * FVector(1, 1, 6), true);
		Puff(FVector(450, 220, 180), FVector::ZeroVector, ImpactSand, false, &SandColor);
	}
	Recoil =FMath::FInterpTo(Recoil, 0.0f, DeltaSeconds, RecoilSettle);
	TickPuffs(DeltaSeconds);
	if (Time > WarmupSeconds && Warmups.Num() > 0)
	{
		for (UStaticMeshComponent* W : Warmups) { if (W) { W->DestroyComponent(); } }
		Warmups.Reset();
		if (WarmupDecal) { WarmupDecal->DestroyComponent(); WarmupDecal = nullptr; }
	}
	SetActorLocationAndRotation(BaseLocation + FVector(0, 0, BobAmplitude * FMath::Sin(Time * BobSpeed)),
		FRotator(0.0f, GetActorRotation().Yaw, 2.5f * FMath::Sin(Time * BobSpeed * 1.3f) + Recoil * RecoilSign));
	for (int32 I = Flashes.Num() - 1; I >= 0; --I)
	{
		FRRCannonFlash& F = Flashes[I];
		F.Age += DeltaSeconds;
		const float K = 1.0f - FMath::Clamp(F.Age / FMath::Max(F.Life, 0.01f), 0.0f, 1.0f);
		if (F.Light) { F.Light->SetIntensity(F.Peak * K * K); }
		if (K <= 0.0f)
		{
			if (F.Light) { F.Light->DestroyComponent(); }
			Flashes.RemoveAt(I);
		}
	}
	const URRMatchConfig* C = URRMatchConfig::Get(this);
	if (!C)
	{
		return;
	}
	for (int32 I = Shots.Num() - 1; I >= 0; --I)
	{
		FRRCannonShot& S = Shots[I];
		S.Age += DeltaSeconds;
		const float Warn = FMath::Max(C->CannonWarnSeconds, 0.1f);
		const float A = FMath::Clamp(S.Age / Warn, 0.0f, 1.0f);
		const FVector P = FMath::Lerp(S.From, S.Target, A) + FVector(0, 0, 4.0f * C->CannonArcHeight * A * (1.0f - A));
		if (S.Ball)
		{
			S.Ball->SetWorldLocationAndRotation(P, S.Spin * S.Age);
			S.TrailClock -= DeltaSeconds;
			if (S.TrailClock <= 0.0f)
			{
				S.TrailClock = TrailInterval;
				Puff(P, FVector(0, 0, PuffRise * 0.3f), TrailPuff, false);
			}
		}
		if (!S.bWhistled && Warn - S.Age <= WhistleLead)
		{
			S.bWhistled = true;
			RRFeedback::Sound(this, TEXT("CannonWhistle"), S.Target, 0.9f, 1.0f);
		}
		if (S.DecalMID)
		{
			// Steady at first, then blinking faster in the last 30 % (read: "move now"); the fill grows to the ring.
			const bool bOn = A < 0.7f || FMath::Fmod(S.Age, 0.12f) < 0.08f;
			S.DecalMID->SetScalarParameterValue(TEXT("Opacity"), bOn ? 1.0f : 0.25f);
			S.DecalMID->SetScalarParameterValue(TEXT("Fill"), FMath::Lerp(0.05f, 0.86f, A));
		}
		if (A >= 1.0f)
		{
			Impact(S);
			if (S.Decal) { S.Decal->DestroyComponent(); }
			if (S.Ball) { S.Ball->DestroyComponent(); }
			Shots.RemoveAt(I);
		}
	}
	const IRRMatchInfo* Match = Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode());
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	QuietLeft = FMath::Max(0.0f, QuietLeft - DeltaSeconds);
	if (!C->bCannonsEnabled || !Match || !Pawn || Match->RR_State() != ERRMatchState::Active || Match->RR_Island() < MinIsland
		|| Match->RR_Island() > MaxIsland || Match->RR_Island() >= Match->RR_NumIslands() - 1)
	{
		return; // each ship covers its own stretch; quiet on the treasure island (the dig is the finale)
	}
	Clock -= DeltaSeconds;
	const UPawnMovementComponent* M = Pawn->GetMovementComponent();
	if (Clock > 0.0f || QuietLeft > 0.0f || Shots.Num() > 0 || !M || !M->IsMovingOnGround())
	{
		return;
	}
	FVector Target;
	if (PickTarget(Pawn, Target))
	{
		Fire(Target);
		// Volley: more balls around the first, never on top of it, so there is always a gap to step into.
		TArray<FVector> Landed = { Target };
		for (int32 V = 1, Tries = 0; V < Volley && Tries < 12; ++Tries)
		{
			FVector Extra;
			if (PickTarget(Pawn, Extra) && Landed.ContainsByPredicate([&](const FVector& L) { return FVector::Dist2D(L, Extra) < VolleySpacing; }) == false)
			{
				Fire(Extra);
				Landed.Add(Extra);
				++V;
			}
		}
		Clock = C->CannonInterval;
	}
	else
	{
		Clock = C->CannonRetrySeconds;
	}
}

#undef LOCTEXT_NAMESPACE
