// Copyright Ripe Run. All Rights Reserved.

#include "Actors/RRThrownFruit.h"
#include "Actors/RRSplat.h"
#include "Feedback/RRFeedback.h"
#include "Framework/RREventSubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

ARRThrownFruit::ARRThrownFruit()
{
	PrimaryActorTick.bCanEverTick = true;
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(10.0f);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	RootComponent = Collision;
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Collision);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Projectile = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Projectile"));
	Projectile->bShouldBounce = false;
	Projectile->ProjectileGravityScale = 1.0f;
	Projectile->bRotationFollowsVelocity = false;
	Projectile->bAutoActivate = false;
	SplatClass = ARRSplat::StaticClass();
}

void ARRThrownFruit::Launch(ERRFruitType InType, float InRipeness, const FVector& Velocity)
{
	Type = InType;
	Ripeness = InRipeness;
	const FString Name = RRFruit::TypeName(Type).ToString();
	if (UStaticMesh* M = RRFeedback::FindMesh(this, FName(*(TEXT("Fruit_") + Name))))
	{
		Visual->SetStaticMesh(M);
	}
	if (UMaterialInterface* Mat = RRFeedback::FindMaterial(this, FName(*(TEXT("Fruit_") + Name))))
	{
		if (UMaterialInstanceDynamic* MID = Visual->CreateDynamicMaterialInstance(0, Mat))
		{
			MID->SetScalarParameterValue(TEXT("Ripeness"), Ripeness);
		}
	}
	Projectile->OnProjectileStop.AddDynamic(this, &ARRThrownFruit::HandleStop);
	Projectile->Velocity = Velocity;
	Projectile->Activate(true);
}

void ARRThrownFruit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	Visual->AddLocalRotation(FRotator(360.0f * DeltaSeconds, 140.0f * DeltaSeconds, 0.0f));
	if (!bDone && (GetActorLocation().Z < SeaZ || Age > MaxLife))
	{
		Finish(GetActorLocation(), false);
	}
}

void ARRThrownFruit::HandleStop(const FHitResult& Hit)
{
	if (!bDone)
	{
		Finish(Hit.ImpactPoint, Hit.ImpactPoint.Z > SeaZ + 2.0f);
	}
}

void ARRThrownFruit::Finish(const FVector& Where, bool bOnLand)
{
	bDone = true;
	if (bOnLand && SplatClass)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ARRSplat* Splat = GetWorld()->SpawnActor<ARRSplat>(SplatClass, Where + FVector(0.0f, 0.0f, 1.5f), FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), P))
		{
			Splat->Init(Type);
			if (URREventSubsystem* E = URREventSubsystem::Get(this))
			{
				E->OnSplat.Broadcast(Type, Where, Splat);
			}
		}
	}
	else
	{
		RRFeedback::Vfx(this, TEXT("Splash"), FVector(Where.X, Where.Y, SeaZ), FRotator::ZeroRotator, 0.5f);
		RRFeedback::Sound(this, TEXT("Plop"), Where, 0.7f);
	}
	Destroy();
}
