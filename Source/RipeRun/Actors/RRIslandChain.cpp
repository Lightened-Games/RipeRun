// Copyright Ripe Run. All Rights Reserved.

#include "Actors/RRIslandChain.h"
#include "GameFramework/GameModeBase.h"
#include "Actors/RRFruitTree.h"
#include "Actors/RRBarricade.h"
#include "Actors/RRTreasureChest.h"
#include "Actors/RRHazards.h"
#include "Actors/RRCannonShip.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/BoxComponent.h"
#include "Data/RRMatchConfig.h"
#include "Feedback/RRFeedback.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "RipeRun.h"

ARRIslandChain::ARRIslandChain()
{
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	PrimaryActorTick.bCanEverTick = true;
	Sea = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sea"));
	Sea->SetupAttachment(Root);
	Sea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sea->SetCastShadow(false);
	TreeClass = ARRFruitTree::StaticClass();
	BarricadeClass = ARRBarricade::StaticClass();
	ChestClass = ARRTreasureChest::StaticClass();
	TreeMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/RipeRun/Meshes/SM_RR_IslandTree.SM_RR_IslandTree")));
	Tags.Add(TEXT("RR.Course"));
}

void ARRIslandChain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Rising tide: the sea plane climbs with the match clock and floods the beaches.
	if (const IRRMatchInfo* M = Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode()))
	{
		FVector L = Sea->GetComponentLocation();
		L.Z = SeaZ + M->RR_TideZ();
		Sea->SetWorldLocation(L);
	}
}

void ARRIslandChain::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Plane = RRFeedback::FindMesh(this, TEXT("Sea")))
	{
		Sea->SetStaticMesh(Plane);
		Sea->SetWorldLocation(FVector(6000.0f, 0.0f, SeaZ));
		Sea->SetWorldScale3D(FVector(SeaSize / 100.0f, SeaSize / 100.0f, 1.0f));
	}
	if (UMaterialInterface* Water = RRFeedback::FindMaterial(this, TEXT("Sea")))
	{
		Sea->SetMaterial(0, Water);
	}
	BuildIslands();
	BuildPlacements();
}

UStaticMeshComponent* ARRIslandChain::AddMesh(UStaticMesh* Mesh, UMaterialInterface* Mat, const FTransform& Xf, bool bCollide)
{
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Root);
	C->SetStaticMesh(Mesh);
	if (Mat)
	{
		C->SetMaterial(0, Mat);
	}
	C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
	// Place before registering: a registered Static component can't be moved (props piled up at the origin).
	C->SetUsingAbsoluteLocation(true);
	C->SetUsingAbsoluteRotation(true);
	C->SetUsingAbsoluteScale(true);
	C->SetWorldTransform(Xf);
	C->SetMobility(EComponentMobility::Static);
	C->SetReceivesDecals(false); // only the island ground shows the danger-ring decals (not trees, props, signs)
	C->RegisterComponent();
	AddInstanceComponent(C);
	return C;
}

void ARRIslandChain::BuildIslands()
{
	const URRMatchConfig* Config = URRMatchConfig::Get(this);
	Islands.Reset();
	if (!Config || !Config->Islands)
	{
		UE_LOG(LogRipeRun, Error, TEXT("[RipeRun] No island table"));
		return;
	}
	TArray<FRRIslandRow*> Rows;
	Config->Islands->GetAllRows<FRRIslandRow>(TEXT("Islands"), Rows);
	for (const FRRIslandRow* R : Rows)
	{
		Islands.Add(*R);
	}
	Islands.Sort([](const FRRIslandRow& A, const FRRIslandRow& B) { return A.Index < B.Index; });
	UMaterialInterface* Sand = RRFeedback::FindMaterial(this, TEXT("Island"));
	for (const FRRIslandRow& R : Islands)
	{
		if (UStaticMeshComponent* C = AddMesh(R.Mesh.LoadSynchronous(), Sand, FTransform(R.Center), true))
		{
			C->SetReceivesDecals(true);
			IslandMeshes.Add(C);
		}
	}
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Built %d islands"), Islands.Num());
}

bool ARRIslandChain::GroundAt(const FVector& XY, FVector& Out) const
{
	// Trace the island components directly: newly registered bodies are not in the scene query structure yet.
	const FVector From(XY.X, XY.Y, 3000.0f);
	const FVector To(XY.X, XY.Y, -500.0f);
	float BestZ = -TNumericLimits<float>::Max();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(RRGround), true);
	for (UPrimitiveComponent* C : IslandMeshes)
	{
		FHitResult Hit;
		if (C && C->LineTraceComponent(Hit, From, To, Q) && Hit.ImpactPoint.Z > BestZ)
		{
			BestZ = Hit.ImpactPoint.Z;
		}
	}
	if (BestZ > -TNumericLimits<float>::Max())
	{
		Out = FVector(XY.X, XY.Y, BestZ);
		return true;
	}
	Out = FVector(XY.X, XY.Y, SeaZ);
	UE_LOG(LogRipeRun, Warning, TEXT("[RipeRun] No ground under %s"), *XY.ToString());
	return false;
}

void ARRIslandChain::BuildPlacements()
{
	const URRMatchConfig* Config = URRMatchConfig::Get(this);
	if (!Config || !Config->Placements)
	{
		return;
	}
	TArray<FRRPlacementRow*> Rows;
	Config->Placements->GetAllRows<FRRPlacementRow>(TEXT("Placements"), Rows);
	// Pass 1 trees, signs, barricade and chest read the bare island surface; props come last.
	Rows.StableSort([](const FRRPlacementRow& A, const FRRPlacementRow& B) { return (A.Kind == ERRPlacementKind::Prop) < (B.Kind == ERRPlacementKind::Prop); });
	UStaticMesh* Tree = TreeMesh.LoadSynchronous();
	int32 Count = 0;
	for (const FRRPlacementRow* R : Rows)
	{
		FVector Loc = R->Location;
		if (R->bSnapToGround)
		{
			FVector G;
			GroundAt(R->Location, G);
			Loc = G + FVector(0.0f, 0.0f, R->Location.Z);
		}
		const FRotator Rot(0.0f, R->Yaw, 0.0f);
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		P.Owner = this;
		switch (R->Kind)
		{
		case ERRPlacementKind::Prop:
		{
			UStaticMeshComponent* PropMesh = AddMesh(R->Mesh.LoadSynchronous(), R->Material.LoadSynchronous(), FTransform(Rot, Loc, R->Scale), R->bCollide);
			// Tall dressing trees get the same camera canopy blocker as fruit trees: the spring arm pulls in front of the
			// leaves instead of sitting inside them (user screenshot 2026-11-13, camera inside a tree at the fork).
			const FString MeshName = R->Mesh.ToSoftObjectPath().GetAssetName();
			if (PropMesh && (MeshName.Contains(TEXT("IslandTree")) || MeshName.Contains(TEXT("Pachira"))))
			{
				// Solid to the pirate (trunk and branches), invisible to cannon aim and ground traces.
				PropMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				PropMesh->SetCollisionObjectType(ECC_WorldDynamic);
				PropMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
				PropMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
				const FBox B = PropMesh->Bounds.GetBox();
				const float CanopyZ = B.Min.Z + 0.45f * (B.Max.Z - B.Min.Z);
				UBoxComponent* Block = NewObject<UBoxComponent>(this);
				Block->SetupAttachment(Root);
				Block->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				Block->SetCollisionObjectType(ECC_WorldDynamic);
				Block->SetCollisionResponseToAllChannels(ECR_Ignore);
				Block->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
				Block->SetCanEverAffectNavigation(false);
				Block->SetUsingAbsoluteLocation(true);
				Block->SetUsingAbsoluteRotation(true);
				Block->SetBoxExtent(FVector(B.GetExtent().X * 0.8f, B.GetExtent().Y * 0.8f, (B.Max.Z - CanopyZ) * 0.5f));
				Block->SetWorldLocation(FVector(B.GetCenter().X, B.GetCenter().Y, (B.Max.Z + CanopyZ) * 0.5f));
				Block->RegisterComponent();
				AddInstanceComponent(Block);
			}
			break;
		}
		case ERRPlacementKind::Tree:
		{
			if (ARRFruitTree* T = GetWorld()->SpawnActor<ARRFruitTree>(TreeClass, Loc, Rot, P))
			{
				TArray<FString> Parts;
				R->Spots.ParseIntoArray(Parts, TEXT(";"));
				TArray<float> Spots;
				for (const FString& S : Parts)
				{
					Spots.Add(FCString::Atof(*S));
				}
				const bool bBush = R->Fruit == ERRFruitType::Golden;
				T->Setup(R->Fruit, Spots, bBush ? nullptr : (R->Mesh.IsNull() ? Tree : R->Mesh.LoadSynchronous()), R->Scale.X * TreeScale);
				UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Tree %s at %s with %d spot(s); first fruit at %s"), *RRFruit::TypeName(R->Fruit).ToString(), *Loc.ToString(), T->RR_NumSpots(), *T->RR_SpotLocation(0).ToString());
			}
			break;
		}
		case ERRPlacementKind::Sign:
		{
			// Upgrade 3 (reviewer: the painted glyph boards looked weird): a driftwood post, an arrow plank along the
			// route, and a small crate on top holding the real fruit to use here, ripe-coloured.
			const FTransform Xf(Rot, Loc, R->Scale);
			AddMesh(RRFeedback::FindMesh(this, TEXT("SignPost")), RRFeedback::FindMaterial(this, TEXT("SignWood")), Xf, true);
			AddMesh(RRFeedback::FindMesh(this, TEXT("SignArrow")), RRFeedback::FindMaterial(this, TEXT("SignWood")), Xf, true); // solid: the pirate no longer walks through it
			TArray<FString> Fruits;
			R->Param.ParseIntoArray(Fruits, TEXT(";"));
			if (Fruits.Num() > 0)
			{
				UStaticMesh* CrateMesh = RRFeedback::FindMesh(this, TEXT("Crate"));
				const float CrateSize = 62.0f;
				const float CS = CrateMesh ? CrateSize / FMath::Max(2.0f * CrateMesh->GetBounds().BoxExtent.GetMax(), 1.0f) : 1.0f;
				const float CrateTop = SignPostHeight;
				if (UStaticMeshComponent* Crate = AddMesh(CrateMesh, nullptr, FTransform(Rot, Loc + FVector(0, 0, CrateTop - (CrateMesh ? CrateMesh->GetBounds().GetBox().Min.Z * CS : 0.0f)), FVector(CS)), true))
				{
					const float Top = Crate->Bounds.GetBox().Max.Z;
					for (int32 I = 0; I < Fruits.Num(); ++I)
					{
						const FName Name(*(TEXT("Fruit_") + Fruits[I]));
						UStaticMesh* FM = RRFeedback::FindMesh(this, Name);
						// The fruit rests ON the crate, sized to fit inside its width: it used to be bigger than the crate
						// and sunk into it, poking out of the sides (user 2026-11-16).
						const float Slot = (CrateSize * 0.8f) / FMath::Max(Fruits.Num(), 1);
						float FS = SignFruitScale;
						float LiftZ = 0.0f;
						if (FM)
						{
							const FBox FB = FM->GetBounds().GetBox();
							FS = FMath::Min(SignFruitScale, Slot / FMath::Max(2.0f * FMath::Max(FB.GetExtent().X, FB.GetExtent().Y), 1.0f));
							LiftZ = -FB.Min.Z * FS; // bottom of the fruit on the crate lid
						}
						const float Off = (I - (Fruits.Num() - 1) * 0.5f) * Slot;
						const FVector At = Loc * FVector(1, 1, 0) + FVector(0, 0, Top + LiftZ) + Rot.RotateVector(FVector(0, Off, 0));
						if (UStaticMeshComponent* F = AddMesh(FM, nullptr, FTransform(Rot, At, FVector(FS)), false))
						{
							if (UMaterialInterface* Mat = RRFeedback::FindMaterial(this, Name))
							{
								if (UMaterialInstanceDynamic* MID = F->CreateDynamicMaterialInstance(0, Mat))
								{
									MID->SetScalarParameterValue(TEXT("Ripeness"), 0.62f);
								}
							}
						}
					}
				}
			}
			break;
		}
		case ERRPlacementKind::Trap:
			GetWorld()->SpawnActor<ARRSnapTrap>(ARRSnapTrap::StaticClass(), Loc, Rot, P);
			break;
		case ERRPlacementKind::Float:
			GetWorld()->SpawnActor<ARRFloatBarrel>(ARRFloatBarrel::StaticClass(), R->Location, Rot, P);
			break;
		case ERRPlacementKind::Bridge:
			if (ARRRopeBridge* Br = GetWorld()->SpawnActor<ARRRopeBridge>(ARRRopeBridge::StaticClass(), R->Location, FRotator::ZeroRotator, P))
			{
				Br->Setup(ParseVec(R->Param));
			}
			break;
		case ERRPlacementKind::Geyser:
			if (ARRGeyser* G = GetWorld()->SpawnActorDeferred<ARRGeyser>(ARRGeyser::StaticClass(), FTransform(Rot, Loc), this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				if (!R->Param.IsEmpty())
				{
					G->LaunchSpeed = FCString::Atof(*R->Param);
				}
				G->FinishSpawning(FTransform(Rot, Loc));
			}
			break;
		case ERRPlacementKind::Crab:
			if (ARRCrab* Cr = GetWorld()->SpawnActor<ARRCrab>(ARRCrab::StaticClass(), Loc, Rot, P))
			{
				Cr->Setup(ParseVec(R->Param));
				++TotalCoins; // a stomped crab drops one
			}
			break;
		case ERRPlacementKind::Roller:
			if (ARRBarrelRoller* Ro = GetWorld()->SpawnActor<ARRBarrelRoller>(ARRBarrelRoller::StaticClass(), Loc, Rot, P))
			{
				Ro->Setup(ParseVec(R->Param));
			}
			break;
		case ERRPlacementKind::Coin:
		{
			const bool bTide = R->Param.Equals(TEXT("Tide"));
			if (ARRDoubloon* Co = GetWorld()->SpawnActorDeferred<ARRDoubloon>(ARRDoubloon::StaticClass(), FTransform(Rot, bTide ? R->Location : Loc), this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Co->bRideTide = bTide;
				Co->FinishSpawning(FTransform(Rot, bTide ? R->Location : Loc));
				++TotalCoins;
			}
			break;
		}
		case ERRPlacementKind::Ship:
		{
			TArray<FString> Parts;
			R->Param.ParseIntoArray(Parts, TEXT(";"));
			if (ARRCannonShip* S = GetWorld()->SpawnActorDeferred<ARRCannonShip>(ARRCannonShip::StaticClass(), FTransform(Rot, R->Location), this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				S->MinIsland = Parts.IsValidIndex(0) ? FCString::Atoi(*Parts[0]) : 1;
				S->MaxIsland = Parts.IsValidIndex(1) ? FCString::Atoi(*Parts[1]) : 6;
				S->Volley = Parts.IsValidIndex(2) ? FCString::Atoi(*Parts[2]) : 1;
				S->bWarmup = !bShipWarmedUp;
				bShipWarmedUp = true;
				S->FinishSpawning(FTransform(Rot, R->Location));
			}
			break;
		}
		case ERRPlacementKind::Barricade:
		{
			if (ARRBarricade* B = GetWorld()->SpawnActorDeferred<ARRBarricade>(BarricadeClass, FTransform(Rot, Loc), this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				B->HalfExtent = R->Scale;
				B->FinishSpawning(FTransform(Rot, Loc + FVector(0.0f, 0.0f, R->Scale.Z)));
			}
			break;
		}
		case ERRPlacementKind::Drift:
			if (ARRDrifter* D = GetWorld()->SpawnActor<ARRDrifter>(ARRDrifter::StaticClass(), R->Location, Rot, P))
			{
				D->Setup(R->Mesh.LoadSynchronous(), R->Material.LoadSynchronous(), R->Scale, R->Param.IsEmpty() ? 1.0f : FCString::Atof(*R->Param));
			}
			break;
		case ERRPlacementKind::Flock:
		{
			TArray<FString> Parts;
			R->Param.ParseIntoArray(Parts, TEXT(";"));
			if (ARRFlock* F = GetWorld()->SpawnActor<ARRFlock>(ARRFlock::StaticClass(), R->Location, Rot, P))
			{
				F->Setup(Parts.IsValidIndex(0) ? FCString::Atoi(*Parts[0]) : 5, Parts.IsValidIndex(1) ? FCString::Atof(*Parts[1]) : 900.0f,
					Parts.IsValidIndex(2) ? FCString::Atof(*Parts[2]) : 1200.0f);
			}
			break;
		}
		case ERRPlacementKind::Chest:
		{
			ChestLocation = Loc;
			GetWorld()->SpawnActor<ARRTreasureChest>(ChestClass, Loc, Rot, P);
			break;
		}
		}
		++Count;
	}
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Placed %d rows"), Count);
}

int32 ARRIslandChain::RR_IslandAt(const FVector& Location) const
{
	// The fork puts two islands side by side in the same X band: take the one whose checkpoint lane (Y) is closer.
	int32 Best = INDEX_NONE;
	float BestDY = TNumericLimits<float>::Max();
	for (const FRRIslandRow& R : Islands)
	{
		if (Location.X >= R.MinX && Location.X < R.MaxX)
		{
			const float DY = FMath::Abs(Location.Y - R.Checkpoint.Y);
			if (DY < BestDY)
			{
				BestDY = DY;
				Best = R.Index;
			}
		}
	}
	return Best;
}

FVector ARRIslandChain::ParseVec(const FString& S)
{
	TArray<FString> P;
	S.ParseIntoArray(P, TEXT(";"));
	return FVector(P.IsValidIndex(0) ? FCString::Atof(*P[0]) : 0.0f, P.IsValidIndex(1) ? FCString::Atof(*P[1]) : 0.0f, P.IsValidIndex(2) ? FCString::Atof(*P[2]) : 0.0f);
}

FVector ARRIslandChain::RR_Checkpoint(int32 Island) const
{
	for (const FRRIslandRow& R : Islands)
	{
		if (R.Index == Island)
		{
			return R.Checkpoint;
		}
	}
	return Islands.Num() ? Islands[0].Checkpoint : FVector(0, 0, 300);
}
