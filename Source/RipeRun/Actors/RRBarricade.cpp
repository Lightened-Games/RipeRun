// Copyright Ripe Run. All Rights Reserved.

#include "Actors/RRBarricade.h"
#include "Feedback/RRFeedback.h"
#include "Framework/RREventSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

#define LOCTEXT_NAMESPACE "RipeRun"

ARRBarricade::ARRBarricade()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetCollisionProfileName(TEXT("BlockAll"));
	RootComponent = Blocker;
	Tags.Add(TEXT("RR.Barricade"));
}

void ARRBarricade::BeginPlay()
{
	Super::BeginPlay();
	Blocker->SetBoxExtent(HalfExtent);
	Build();
}

void ARRBarricade::Build()
{
	UStaticMesh* Plank = RRFeedback::FindMesh(this, TEXT("Plank"));
	UMaterialInterface* Wood = RRFeedback::FindMaterial(this, TEXT("Planks"));
	UStaticMesh* Crate = RRFeedback::FindMesh(this, TEXT("Crate"));
	UStaticMesh* Rope = RRFeedback::FindMesh(this, TEXT("Rope"));
	UMaterialInterface* RopeMat = RRFeedback::FindMaterial(this, TEXT("Rope"));
	auto Add = [this](UStaticMesh* M, UMaterialInterface* Mat, const FVector& Loc, const FRotator& Rot, const FVector& Scale)
	{
		if (!M) { return; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(Blocker);
		C->SetStaticMesh(M);
		if (Mat) { C->SetMaterial(0, Mat); }
		C->SetCollisionProfileName(TEXT("NoCollision"));
		C->RegisterComponent();
		C->SetRelativeLocationAndRotation(Loc, Rot);
		C->SetRelativeScale3D(Scale);
		AddInstanceComponent(C);
		Pieces.Add(C);
	};
	// Sharpened stakes side by side (the plank mesh is 20 x 100 x 100 cm at scale 1, origin at its base).
	const float Span = HalfExtent.Y * 2.0f;
	for (int32 I = 0; I < Planks; ++I)
	{
		const float Y = -HalfExtent.Y + Span * (I + 0.5f) / Planks;
		const float H = HalfExtent.Z * 2.0f * (0.92f + 0.08f * ((I * 37) % 5) / 4.0f);
		Add(Plank, Wood, FVector(((I % 2) ? 6.0f : -6.0f), Y, -HalfExtent.Z), FRotator(0.0f, 0.0f, ((I * 13) % 7 - 3) * 1.2f),
			FVector(1.0f, Span / Planks / 100.0f * 0.94f, H / 100.0f));
	}
	// Two cross rails and rope lashings.
	for (const float Z : { -HalfExtent.Z * 0.45f, HalfExtent.Z * 0.35f })
	{
		Add(Plank, Wood, FVector(-24.0f, -HalfExtent.Y * 1.02f, Z), FRotator(0.0f, 0.0f, 90.0f), FVector(0.7f, 0.35f, Span * 1.04f / 100.0f));
		Add(Rope, RopeMat, FVector(-27.0f, 0.0f, Z + 18.0f), FRotator::ZeroRotator, FVector(1.0f, Span / 100.0f, 1.0f));
	}
	// Crates braced against the near side.
	Add(Crate, nullptr, FVector(-75.0f, -HalfExtent.Y * 0.55f, -HalfExtent.Z), FRotator(0.0f, 12.0f, 0.0f), FVector(1.0f));
	Add(Crate, nullptr, FVector(-70.0f, HalfExtent.Y * 0.5f, -HalfExtent.Z), FRotator(0.0f, -8.0f, 0.0f), FVector(0.9f));
}

void ARRBarricade::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (DebrisAge < 0.0f)
	{
		return;
	}
	DebrisAge += DeltaSeconds;
	const float K = 1.0f - FMath::Clamp((DebrisAge - DebrisHoldSeconds) / FMath::Max(DebrisShrinkSeconds, 0.01f), 0.0f, 1.0f);
	for (int32 I = 0; I < Pieces.Num(); ++I)
	{
		if (!Pieces[I] || !PieceScales.IsValidIndex(I))
		{
			continue;
		}
		if (K <= 0.0f)
		{
			Pieces[I]->SetSimulatePhysics(false);
			Pieces[I]->SetVisibility(false);
			Pieces[I]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		else if (K < 1.0f)
		{
			Pieces[I]->SetWorldScale3D(PieceScales[I] * K);
		}
	}
	if (K <= 0.0f)
	{
		DebrisAge = -1.0f;
		SetActorTickEnabled(false);
	}
}

bool ARRBarricade::RR_Smash(int32 Hits, AActor* By, const FVector& Direction)
{
	if (HitPoints <= 0 || Hits <= 0)
	{
		return false;
	}
	HitPoints -= Hits;
	const bool bBroken = HitPoints <= 0;
	URREventSubsystem* E = URREventSubsystem::Get(this);
	if (!bBroken)
	{
		// Cracked: the stakes lean.
		for (int32 I = 0; I < Pieces.Num(); ++I)
		{
			Pieces[I]->AddLocalRotation(FRotator(((I % 3) - 1) * CrackDegrees, 0.0f, ((I % 2) ? 1.0f : -1.0f) * CrackDegrees * 0.5f));
		}
		if (E)
		{
			E->OnNotice.Broadcast(LOCTEXT("Cracked", "CRACKED  \u00B7  NEEDS A RIPE IRON FRUIT"), false);
		}
	}
	else
	{
		Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		const FVector Push = Direction.GetSafeNormal2D(UE_SMALL_NUMBER, GetActorForwardVector());
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Push);
		PieceScales.Reset();
		DebrisAge = 0.0f;
		SetActorTickEnabled(true);
		for (UStaticMeshComponent* P : Pieces)
		{
			PieceScales.Add(P->GetComponentScale());
			// Each plank leaves toward its own side of the gap, clearing the path the player runs through.
			const float SideSign = FVector::DotProduct(P->GetComponentLocation() - GetActorLocation(), Side) >= 0.0f ? 1.0f : -1.0f;
			P->SetCollisionProfileName(TEXT("PhysicsActor"));
			P->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			P->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			P->SetSimulatePhysics(true);
			P->SetMassOverrideInKg(NAME_None, 12.0f, true);
			const FVector Rand(FMath::FRandRange(-0.3f, 0.3f), FMath::FRandRange(-0.6f, 0.6f), FMath::FRandRange(0.3f, 0.8f));
			P->AddImpulse((Push * 0.5f + Side * SideSign * SideThrow + Rand) * BreakImpulse, NAME_None, true);
			P->AddAngularImpulseInDegrees(FVector(FMath::FRandRange(-400.0f, 400.0f), FMath::FRandRange(-400.0f, 400.0f), FMath::FRandRange(-200.0f, 200.0f)), NAME_None, true);
		}
	}
	if (E)
	{
		E->OnBarricade.Broadcast(GetActorLocation(), bBroken);
	}
	return bBroken;
}

#undef LOCTEXT_NAMESPACE
