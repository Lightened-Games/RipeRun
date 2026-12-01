// Copyright Ripe Run. All Rights Reserved.

#include "Actors/RRIceStrip.h"
#include "Feedback/RRFeedback.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Interfaces/RRInterfaces.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"

ARRIceStrip::ARRIceStrip()
{
	PrimaryActorTick.bCanEverTick = true;
	Floor = CreateDefaultSubobject<UBoxComponent>(TEXT("Floor"));
	Floor->SetCollisionProfileName(TEXT("BlockAll"));
	Floor->SetBoxExtent(FVector(50.0f, HalfWidth, HalfThickness));
	Floor->SetCanEverAffectNavigation(false);
	RootComponent = Floor;
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Floor);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetCastShadow(true);
	Tags.Add(TEXT("RR.Ice"));
}

void ARRIceStrip::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("Ice")))
	{
		Visual->SetStaticMesh(M);
	}
	if (UMaterialInterface* Mat = RRFeedback::FindMaterial(this, TEXT("Ice")))
	{
		Visual->SetMaterial(0, Mat);
	}
	Start = GetActorLocation() + FVector(0.0f, 0.0f, SeaClearance);
	Forward = GetActorForwardVector();
	SpawnTideZ = CurrentTideZ();
	Apply(0.02f, 0.0f);
}

void ARRIceStrip::Init(float InLength, float InSeconds)
{
	Length = FMath::Max(InLength, 100.0f);
	Life = FMath::Max(InSeconds, 0.5f);
	Age = 0.0f;
}

void ARRIceStrip::Apply(float Alpha, float Sink)
{
	// Start stays fixed; the box and mesh extend forward along the strip's +X.
	const float L = FMath::Max(Length * Alpha, 10.0f);
	Floor->SetBoxExtent(FVector(L * 0.5f, HalfWidth, HalfThickness), true);
	Visual->SetRelativeLocation(FVector(-L * 0.5f, 0.0f, 0.0f));
	Visual->SetRelativeScale3D(FVector(L / MeshLength, (HalfWidth * 2.0f) / MeshWidth, 1.0f));
	const float Rise = CurrentTideZ() - SpawnTideZ;
	SetActorLocation(Start + Forward * (L * 0.5f) + FVector(0.0f, 0.0f, Rise - HalfThickness - Sink), false);
}

float ARRIceStrip::CurrentTideZ() const
{
	const UWorld* W = GetWorld();
	const IRRMatchInfo* Mi = W ? Cast<IRRMatchInfo>(W->GetAuthGameMode()) : nullptr;
	return Mi ? Mi->RR_TideZ() : 0.0f;
}

void ARRIceStrip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Grow = FMath::Clamp(Age / FMath::Max(GrowSeconds, 0.01f), 0.0f, 1.0f);
	const float Ease = 1.0f - FMath::Square(1.0f - Grow);
	const float MeltStart = Life - MeltSeconds;
	float Sink = 0.0f;
	if (Age > MeltStart)
	{
		const float M = FMath::Clamp((Age - MeltStart) / FMath::Max(MeltSeconds, 0.01f), 0.0f, 1.0f);
		Sink = M * (HalfThickness * 2.0f + 30.0f);
	}
	Apply(Ease, Sink);
	if (Age >= Life)
	{
		Destroy();
	}
}
