// Copyright Ripe Run. All Rights Reserved.

#include "Actors/RRFruitTree.h"
#include "Data/RRMatchConfig.h"
#include "Data/RRBasketSim.h"
#include "Feedback/RRFeedback.h"
#include "Interfaces/RRInterfaces.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"

ARRFruitTree::ARRFruitTree()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	TreeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TreeMesh"));
	TreeMesh->SetupAttachment(Root);
	TreeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TreeMesh->SetReceivesDecals(false);
	TreeMesh->SetCanEverAffectNavigation(false);
	Trunk = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Trunk"));
	Trunk->SetupAttachment(Root);
	Trunk->InitCapsuleSize(22.0f, 160.0f);
	Trunk->SetRelativeLocation(FVector(0.0f, 0.0f, 160.0f));
	Trunk->SetCollisionProfileName(TEXT("BlockAll"));
	PickVolume = CreateDefaultSubobject<USphereComponent>(TEXT("PickVolume"));
	PickVolume->SetupAttachment(Root);
	PickVolume->InitSphereRadius(220.0f);
	PickVolume->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
	PickVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	PickVolume->SetCollisionObjectType(ECC_WorldDynamic);
	PickVolume->SetCollisionResponseToAllChannels(ECR_Overlap);
	PickVolume->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	PickVolume->SetGenerateOverlapEvents(false);
	CanopyBlock = CreateDefaultSubobject<UBoxComponent>(TEXT("CanopyBlock"));
	CanopyBlock->SetupAttachment(Root);
	CanopyBlock->SetUsingAbsoluteScale(true);
	CanopyBlock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CanopyBlock->SetCollisionObjectType(ECC_WorldDynamic);
	CanopyBlock->SetCollisionResponseToAllChannels(ECR_Ignore);
	CanopyBlock->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
	CanopyBlock->SetGenerateOverlapEvents(false);
	CanopyBlock->SetCanEverAffectNavigation(false);
	Tags.Add(TEXT("RR.Tree"));
}

void ARRFruitTree::Setup(ERRFruitType InType, const TArray<float>& InSpots, UStaticMesh* InTree, float InTreeScale)
{
	Type = InType;
	StartRipeness = InSpots;
	if (InTree)
	{
		TreeMesh->SetStaticMesh(InTree);
		// Solid to the pirate along its real (leaning) trunk and branches, using the mesh's own triangles; WorldDynamic so
		// cannon aim and ground traces (WorldStatic) ignore it (user 2026-11-14: "make all the islands, trees, crabs solid").
		TreeMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		TreeMesh->SetCollisionObjectType(ECC_WorldDynamic);
		TreeMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		TreeMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		TreeMesh->SetRelativeScale3D(FVector(InTreeScale, InTreeScale, InTreeScale * TreeHeightRatio));
		// The CC0 tree's canopy overhangs toward its local +Y: turn that side away from the route (Y = 0) so it never covers the camera.
		const float WantWorldYaw = GetActorLocation().Y < 0.0f ? 180.0f : 0.0f;
		TreeMesh->SetRelativeRotation(FRotator(0.0f, WantWorldYaw - GetActorRotation().Yaw, 0.0f));
		TreeMesh->UpdateBounds();
		const FBox B = TreeMesh->Bounds.GetBox();
		const float Bottom = B.Min.Z + CanopyStartFraction * (B.Max.Z - B.Min.Z);
		const FVector Ext = B.GetExtent();
		CanopyBlock->SetBoxExtent(FVector(Ext.X * CanopyBlockXY, Ext.Y * CanopyBlockXY, (B.Max.Z - Bottom) * 0.5f));
		CanopyBlock->SetWorldLocation(FVector(B.GetCenter().X, B.GetCenter().Y, (B.Max.Z + Bottom) * 0.5f));
		CanopyBlock->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	else
	{
		TreeMesh->SetVisibility(false);
		Trunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PickVolume->SetRelativeLocation(FVector(0.0f, 0.0f, GoldenHeight));
	}
	BuildSpots();
}

void ARRFruitTree::BeginPlay()
{
	Super::BeginPlay();
	if (!bBuilt)
	{
		BuildSpots();
	}
}

void ARRFruitTree::BuildSpots()
{
	for (FRRFruitSpot& S : Spots)
	{
		if (S.Fruit) { S.Fruit->DestroyComponent(); }
		if (S.Stem) { S.Stem->DestroyComponent(); }
	}
	Spots.Reset();
	bBuilt = true;
	const FName TypeName = RRFruit::TypeName(Type);
	UStaticMesh* FruitMesh = RRFeedback::FindMesh(this, FName(*FString::Printf(TEXT("Fruit_%s"), *TypeName.ToString())));
	UMaterialInterface* FruitMat = RRFeedback::FindMaterial(this, FName(*FString::Printf(TEXT("Fruit_%s"), *TypeName.ToString())));
	UStaticMesh* StemMesh = RRFeedback::FindMesh(this, TEXT("Stem"));
	UMaterialInterface* StemMat = RRFeedback::FindMaterial(this, TEXT("Stem"));
	const bool bBush = !TreeMesh->GetStaticMesh();
	const int32 N = StartRipeness.Num();
	const float Offset = 0.0f; // spots sit at actor yaw + 360 * i / N (Tools/layout.py relies on it)
	for (int32 I = 0; I < N; ++I)
	{
		FRRFruitSpot S;
		const float Angle = FMath::DegreesToRadians(Offset + 360.0f * I / FMath::Max(N, 1));
		S.Rest = bBush ? FVector(0.0f, 0.0f, GoldenHeight)
			: FVector(FMath::Cos(Angle) * SpotRadius, FMath::Sin(Angle) * SpotRadius, SpotHeight + SpotHeightJitter * ((I % 3) - 1));
		S.Ripeness = StartRipeness[I];
		S.Phase = I * 1.7f;
		S.Fruit = NewObject<UStaticMeshComponent>(this);
		S.Fruit->SetupAttachment(Root);
		S.Fruit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		S.Fruit->SetStaticMesh(FruitMesh);
		S.Fruit->RegisterComponent();
		S.Fruit->SetRelativeLocation(S.Rest);
		if (FruitMat)
		{
			S.MID = S.Fruit->CreateDynamicMaterialInstance(0, FruitMat);
		}
		if (!bBush && StemMesh)
		{
			S.Stem = NewObject<UStaticMeshComponent>(this);
			S.Stem->SetupAttachment(Root);
			S.Stem->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			S.Stem->SetStaticMesh(StemMesh);
			if (StemMat) { S.Stem->SetMaterial(0, StemMat); }
			S.Stem->RegisterComponent();
			S.Stem->SetRelativeLocation(S.Rest);
			S.Stem->SetRelativeScale3D(FVector(1.0f, 1.0f, StemLength / 100.0f));
			// Reach the foliage: stretch the stem up to where the canopy starts, so the fruit hangs from the tree.
			const FBox TreeBox = TreeMesh->Bounds.GetBox();
			const float CanopyZ = TreeBox.Min.Z + CanopyStartFraction * (TreeBox.Max.Z - TreeBox.Min.Z);
			const FVector Top = S.Stem->GetComponentLocation();
			const float Len = FMath::Clamp(CanopyZ - Top.Z + StemEmbed, StemLength, MaxStemLength);
			const FVector Sc = S.Stem->GetComponentScale();
			S.Stem->SetWorldScale3D(FVector(Sc.X, Sc.Y, Len / 100.0f));
		}
		AddInstanceComponent(S.Fruit);
		Spots.Add(S);
		RefreshSpot(Spots.Last());
	}
}

void ARRFruitTree::RefreshSpot(FRRFruitSpot& S)
{
	if (!S.Fruit)
	{
		return;
	}
	S.Fruit->SetVisibility(S.bHanging);
	if (S.Stem)
	{
		S.Stem->SetVisibility(S.bHanging);
	}
	const FRRRipenTuning& T = URRMatchConfig::Get(this)->Ripen;
	const float Grow = FMath::Clamp(S.Ripeness / FMath::Max(T.RipeThreshold, 0.01f), 0.0f, 1.0f);
	S.Fruit->SetRelativeScale3D(FVector(FruitScale * FMath::Lerp(GreenScale, 1.0f, Grow)));
	if (S.MID)
	{
		S.MID->SetScalarParameterValue(TEXT("Ripeness"), S.Ripeness);
	}
}

bool ARRFruitTree::RR_FindFruit(const FVector& From, float Reach, int32& OutSpot, FVector& OutLocation) const
{
	OutSpot = INDEX_NONE;
	float Best = Reach;
	for (int32 I = 0; I < Spots.Num(); ++I)
	{
		if (!Spots[I].bHanging || !Spots[I].Fruit)
		{
			continue;
		}
		const FVector L = Spots[I].Fruit->GetComponentLocation();
		const float D = FVector::Dist(From, L);
		if (D <= Best)
		{
			Best = D;
			OutSpot = I;
			OutLocation = L;
		}
	}
	return OutSpot != INDEX_NONE;
}

bool ARRFruitTree::RR_TakeFruit(int32 Spot, ERRFruitType& OutType, float& OutRipeness)
{
	if (!Spots.IsValidIndex(Spot) || !Spots[Spot].bHanging)
	{
		return false;
	}
	FRRFruitSpot& S = Spots[Spot];
	OutType = Type;
	OutRipeness = S.Ripeness;
	S.bHanging = false;
	S.RegrowLeft = TreeRegrowSeconds;
	// Pickup tween: a copy floats up and shrinks away (Pillar 4).
	if (!Tween)
	{
		Tween = NewObject<UStaticMeshComponent>(this);
		Tween->SetupAttachment(Root);
		Tween->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tween->RegisterComponent();
	}
	Tween->SetStaticMesh(S.Fruit->GetStaticMesh());
	Tween->SetMaterial(0, S.Fruit->GetMaterial(0));
	TweenFrom = S.Fruit->GetRelativeLocation();
	TweenScale = S.Fruit->GetRelativeScale3D();
	Tween->SetRelativeLocation(TweenFrom);
	Tween->SetRelativeScale3D(TweenScale);
	Tween->SetVisibility(true);
	TweenAge = 0.0f;
	RefreshSpot(S);
	return true;
}

float ARRFruitTree::RR_SpotRipeness(int32 Spot) const
{
	return Spots.IsValidIndex(Spot) && Spots[Spot].bHanging ? Spots[Spot].Ripeness : -1.0f;
}

FVector ARRFruitTree::RR_SpotLocation(int32 Spot) const
{
	return Spots.IsValidIndex(Spot) && Spots[Spot].Fruit ? Spots[Spot].Fruit->GetComponentLocation() : GetActorLocation();
}

void ARRFruitTree::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	const UWorld* World = GetWorld();
	const IRRMatchInfo* Match = World ? Cast<IRRMatchInfo>(World->GetAuthGameMode()) : nullptr;
	const bool bRunning = !Match || Match->RR_State() == ERRMatchState::Active;
	const FRRRipenTuning& T = URRMatchConfig::Get(this)->Ripen;
	const bool bBush = !TreeMesh->GetStaticMesh();
	for (FRRFruitSpot& S : Spots)
	{
		if (!S.Fruit)
		{
			continue;
		}
		if (bRunning)
		{
			if (S.bHanging && Type != ERRFruitType::Golden)
			{
				S.Ripeness = FMath::Min(1.0f, S.Ripeness + T.TreeRate * DeltaSeconds);
			}
			else if (!S.bHanging && TreeRegrowSeconds > 0.0f && Type != ERRFruitType::Golden)
			{
				S.RegrowLeft -= DeltaSeconds;
				if (S.RegrowLeft <= 0.0f)
				{
					S.bHanging = true;
					S.Ripeness = RegrowRipeness;
				}
			}
		}
		if (S.bHanging)
		{
			// Gentle sway on the stem (golden fruit bobs instead).
			const float Sway = FMath::Sin(Clock * 1.6f + S.Phase);
			if (bBush)
			{
				S.Fruit->SetRelativeLocation(S.Rest + FVector(0.0f, 0.0f, 8.0f * Sway));
				S.Fruit->SetRelativeRotation(FRotator(0.0f, Clock * 40.0f, 0.0f));
			}
			else
			{
				S.Fruit->SetRelativeRotation(FRotator(SwayDegrees * Sway, S.Phase * 50.0f, SwayDegrees * 0.5f * FMath::Cos(Clock * 1.3f + S.Phase)));
			}
		}
		RefreshSpot(S);
	}
	if (Tween && TweenAge >= 0.0f)
	{
		TweenAge += DeltaSeconds;
		const float A = FMath::Clamp(TweenAge / FMath::Max(PickTweenSeconds, 0.01f), 0.0f, 1.0f);
		const float E = 1.0f - FMath::Square(1.0f - A);
		Tween->SetRelativeLocation(TweenFrom + FVector(0.0f, 0.0f, PickTweenRise * E));
		Tween->SetRelativeScale3D(TweenScale * FMath::Max(0.01f, 1.0f - E));
		if (A >= 1.0f)
		{
			Tween->SetVisibility(false);
			TweenAge = -1.0f;
		}
	}
}
