// Copyright Ripe Run. All Rights Reserved.

#include "Actors/RRTreasureChest.h"
#include "Feedback/RRFeedback.h"
#include "Framework/RREventSubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

ARRTreasureChest::ARRTreasureChest()
{
	PrimaryActorTick.bCanEverTick = true;
	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->InitSphereRadius(150.0f);
	Trigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Trigger->SetGenerateOverlapEvents(true);
	RootComponent = Trigger;
	auto Part = [this](const TCHAR* Name) {
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Trigger);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	Chest = Part(TEXT("Chest"));
	Mound = Part(TEXT("Mound"));
	Ring = Part(TEXT("Ring"));
	Chevron = Part(TEXT("Chevron"));
	Ring->SetCastShadow(false);
	Chevron->SetCastShadow(false);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Trigger);
	Glow->SetRelativeLocation(FVector(0, 0, 120));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(GlowIntensity);
	Glow->SetAttenuationRadius(600.0f);
	Glow->SetLightColor(FLinearColor(1.0f, 0.72f, 0.3f));
	Glow->SetCastShadows(false);
	Tags.Add(TEXT("RR.Chest"));
}

void ARRTreasureChest::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("Chest"))) { Chest->SetStaticMesh(M); }
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("Mound"))) { Mound->SetStaticMesh(M); }
	if (UMaterialInterface* M = RRFeedback::FindMaterial(this, TEXT("SandMound"))) { Mound->SetMaterial(0, M); }
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("Ring"))) { Ring->SetStaticMesh(M); }
	if (UMaterialInterface* M = RRFeedback::FindMaterial(this, TEXT("RingGold"))) { Ring->SetMaterial(0, M); }
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("Chevron"))) { Chevron->SetStaticMesh(M); }
	if (UMaterialInterface* M = RRFeedback::FindMaterial(this, TEXT("Marker"))) { Chevron->SetMaterial(0, M); }
	Chest->SetRelativeScale3D(FVector(ChestScale));
	ChestRest = FVector(0.0f, 0.0f, -Trigger->GetUnscaledSphereRadius() * 0.0f - BuriedDepth);
	Chest->SetRelativeLocationAndRotation(ChestRest, FRotator(0.0f, 90.0f, -6.0f));
	Mound->SetRelativeScale3D(FVector(2.2f, 2.2f, 1.0f));
	Mound->SetVisibility(false); // removed (user 2026-11-14): the pirate's feet sank into it on the victory screen
	Ring->SetRelativeLocation(FVector(0, 0, 3));
	Ring->SetRelativeScale3D(FVector(1.9f));
	Glow->SetIntensity(GlowIntensity);
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ARRTreasureChest::HandleOverlap);
}

void ARRTreasureChest::HandleOverlap(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep)
{
	const APawn* Pawn = Cast<APawn>(Other);
	if (!Pawn || !Pawn->IsPlayerControlled() || bDug)
	{
		return;
	}
	IRRMatchInfo* Match = Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode());
	if (!Match || Match->RR_State() != ERRMatchState::Active)
	{
		return;
	}
	const float Seconds = RR_Dig(Other);
	Match->RR_ReportDig(Seconds);
}

float ARRTreasureChest::RR_Dig(AActor* Digger)
{
	if (bDug)
	{
		return 0.0f;
	}
	bDug = true;
	DigAge = 0.0f;
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnDig.Broadcast(GetActorLocation(), DigSeconds);
	}
	return DigSeconds;
}

void ARRTreasureChest::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	// Proximity check every frame (robust against overlap ordering): the player reaching the chest starts the dig.
	if (!bDug)
	{
		if (const APawn* P = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr)
		{
			if (FVector::Dist2D(P->GetActorLocation(), GetActorLocation()) <= Trigger->GetScaledSphereRadius() && FMath::Abs(P->GetActorLocation().Z - GetActorLocation().Z) < 250.0f)
			{
				HandleOverlap(Trigger, const_cast<APawn*>(P), nullptr, 0, false, FHitResult());
			}
		}
	}
	Chevron->SetRelativeLocationAndRotation(FVector(0, 0, ChevronHeight + ChevronBob * FMath::Sin(Clock * 2.2f)), FRotator(0.0f, Clock * 70.0f, 0.0f));
	if (DigAge >= 0.0f)
	{
		DigAge += DeltaSeconds;
		const float A = FMath::Clamp(DigAge / FMath::Max(DigSeconds, 0.05f), 0.0f, 1.0f);
		const float E = 1.0f - FMath::Square(1.0f - A);
		Chest->SetRelativeLocation(ChestRest + FVector(0, 0, (BuriedDepth + 6.0f) * E) + FVector(FMath::Sin(DigAge * 40.0f) * 2.0f * (1.0f - A), 0, 0));
		Chevron->SetVisibility(A < 0.95f);
		// The mound is dug out as the chest rises: it flattens and spreads, so the pirate's feet stand on it, not in it
		// (user 2026-11-14: "the feet go into sand when winning screen").
		Mound->SetRelativeScale3D(FVector(2.2f + 0.6f * E, 2.2f + 0.6f * E, FMath::Lerp(1.0f, 0.12f, E)));
		Glow->SetIntensity(GlowIntensity * (1.0f + 2.0f * E));
		if (A >= 1.0f && DigAge - DeltaSeconds < DigSeconds)
		{
			if (URREventSubsystem* Ev = URREventSubsystem::Get(this))
			{
				Ev->OnTreasure.Broadcast(GetActorLocation(), 1.0f);
			}
		}
	}
}
