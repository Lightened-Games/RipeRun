// Copyright Ripe Run. All Rights Reserved.

#include "Actors/RRSplat.h"
#include "Actors/RRGull.h"
#include "Feedback/RRFeedback.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

ARRSplat::ARRSplat()
{
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetCastShadow(false);
	RootComponent = Visual;
	GullClass = ARRGull::StaticClass();
	Tags.Add(TEXT("RR.Splat"));
}

void ARRSplat::Init(ERRFruitType InType)
{
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("Splat")))
	{
		Visual->SetStaticMesh(M);
	}
	const FString Mat = FString::Printf(TEXT("Splat_%s"), *RRFruit::TypeName(InType).ToString());
	if (UMaterialInterface* MI = RRFeedback::FindMaterial(this, FName(*Mat)))
	{
		Visual->SetMaterial(0, MI);
	}
	SetActorScale3D(FVector(SplatScale * FMath::FRandRange(0.85f, 1.15f)));
	for (int32 I = 0; GullClass && I < GullsPerSplat; ++I)
	{
		const float A = FMath::DegreesToRadians(140.0f + 70.0f * I);
		const FVector From = GetActorLocation() + FVector(FMath::Cos(A) * GullArriveDistance, FMath::Sin(A) * GullArriveDistance, 900.0f);
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ARRGull* G = GetWorld()->SpawnActor<ARRGull>(GullClass, From, FRotator::ZeroRotator, P))
		{
			G->Init(this, I, GullsPerSplat);
		}
	}
}
