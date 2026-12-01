// Copyright Ripe Run. All Rights Reserved.

#include "Actors/RRGull.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Feedback/RRFeedback.h"
#include "Framework/RREventSubsystem.h"
#include "Interfaces/RRInterfaces.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameModeBase.h"

#define LOCTEXT_NAMESPACE "RipeRun"

ARRGull::ARRGull()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	auto MakePart = [this](const TCHAR* Name) {
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Root);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	Body = MakePart(TEXT("Body"));
	WingL = MakePart(TEXT("WingL"));
	WingR = MakePart(TEXT("WingR"));
	WingL->SetRelativeLocation(FVector(4.0f, -6.0f, 6.0f));
	WingR->SetRelativeLocation(FVector(4.0f, 6.0f, 6.0f));
	WingR->SetRelativeScale3D(FVector(1.0f, -1.0f, 1.0f));
	Ring = CreateDefaultSubobject<UDecalComponent>(TEXT("Ring"));
	Ring->SetupAttachment(Root);
	Ring->SetUsingAbsoluteLocation(true);
	Ring->SetUsingAbsoluteRotation(true);
	Ring->SetUsingAbsoluteScale(true);
	Ring->SortOrder = 10;
	Ring->SetVisibility(false);
}

void ARRGull::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("GullBody"))) { Body->SetStaticMesh(M); }
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("GullWing"))) { WingL->SetStaticMesh(M); WingR->SetStaticMesh(M); }
	if (UMaterialInterface* M = RRFeedback::FindMaterial(this, TEXT("GullBody"))) { Body->SetMaterial(0, M); }
	if (UMaterialInterface* M = RRFeedback::FindMaterial(this, TEXT("Gull"))) { WingL->SetMaterial(0, M); WingR->SetMaterial(0, M); }
	Ring->DecalSize = FVector(250.0f, HitRadius, HitRadius);
	if (UMaterialInterface* M = RRFeedback::FindMaterial(this, TEXT("DangerDecal")))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(M, this);
		MID->SetScalarParameterValue(TEXT("Fill"), 0.5f);
		Ring->SetDecalMaterial(MID);
	}
	SetActorScale3D(FVector(BodyScale));
}

void ARRGull::Init(AActor* InSplat, int32 Index, int32 Count)
{
	Splat = InSplat;
	Home = InSplat ? InSplat->GetActorLocation() : GetActorLocation();
	Angle = 360.0f * Index / FMath::Max(Count, 1);
	Cooldown = DiveInterval * (0.6f + (float)Index / FMath::Max(Count, 1));
	State = ERRGullState::Arrive;
}

FVector ARRGull::OrbitPoint() const
{
	const float A = FMath::DegreesToRadians(Angle);
	return Home + FVector(FMath::Cos(A) * OrbitRadius, FMath::Sin(A) * OrbitRadius, OrbitHeight);
}

void ARRGull::FlyTowards(const FVector& Goal, float Speed, float Dt)
{
	const FVector Loc = GetActorLocation();
	const FVector To = Goal - Loc;
	const float D = To.Size();
	const FVector Step = D > KINDA_SMALL_NUMBER ? To / D * FMath::Min(D, Speed * Dt) : FVector::ZeroVector;
	SetActorLocation(Loc + Step);
	if (Step.SizeSquared2D() > 1.0f)
	{
		const FRotator Want(FMath::Clamp(-Step.Z / FMath::Max(Step.Size(), 1.0f) * 60.0f, -55.0f, 30.0f), Step.Rotation().Yaw, 0.0f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Want, Dt, 6.0f));
	}
}

bool ARRGull::PickTarget(FVector& Out)
{
	TArray<AActor*> Targets;
	UGameplayStatics::GetAllActorsWithTag(this, TEXT("RR.Diveable"), Targets);
	float Best = DiveRadius;
	bool bFound = false;
	for (AActor* T : Targets)
	{
		const float D = FVector::Dist2D(T->GetActorLocation(), Home);
		if (D <= Best)
		{
			Best = D;
			Out = T->GetActorLocation();
			bFound = true;
		}
	}
	return bFound;
}

void ARRGull::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	StateTime += DeltaSeconds;
	const IRRMatchInfo* Match = GetWorld() ? Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode()) : nullptr;
	const bool bActive = !Match || Match->RR_State() == ERRMatchState::Active;

	// Wings: flap while climbing or circling, sweep back in a dive.
	const bool bDiving = State == ERRGullState::Dive;
	const float Flap = bDiving ? -50.0f : FMath::Sin(Clock * FlapRate) * FlapDegrees * (State == ERRGullState::Circle ? 0.55f : 1.0f);
	WingL->SetRelativeRotation(FRotator(0.0f, bDiving ? 25.0f : 0.0f, Flap));
	WingR->SetRelativeRotation(FRotator(0.0f, bDiving ? -25.0f : 0.0f, -Flap));

	switch (State)
	{
	case ERRGullState::Arrive:
		FlyTowards(OrbitPoint(), FlySpeed, DeltaSeconds);
		if (FVector::Dist(GetActorLocation(), OrbitPoint()) < 40.0f)
		{
			State = ERRGullState::Circle;
			StateTime = 0.0f;
		}
		break;
	case ERRGullState::Circle:
	case ERRGullState::Climb:
	{
		Angle = FMath::Fmod(Angle + OrbitSpeedDeg * DeltaSeconds, 360.0f);
		FlyTowards(OrbitPoint(), State == ERRGullState::Climb ? FlySpeed * 0.8f : FlySpeed, DeltaSeconds);
		if (State == ERRGullState::Climb && FVector::Dist(GetActorLocation(), OrbitPoint()) < 60.0f)
		{
			State = ERRGullState::Circle;
		}
		Cooldown -= DeltaSeconds;
		FVector Target;
		if (bActive && State == ERRGullState::Circle && Cooldown <= 0.0f && PickTarget(Target))
		{
			// Mark the spot on the ground: the dive goes there, not to wherever the target moves.
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(RRGull), false, this);
			const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, Target + FVector(0, 0, 200), Target - FVector(0, 0, 600), ECC_WorldStatic, Q);
			DiveTarget = bGround ? Hit.ImpactPoint : Target - FVector(0, 0, 90);
			Ring->SetWorldLocation(DiveTarget);
			Ring->SetWorldRotation(FRotator(-90.0f, 0.0f, 0.0f));
			Ring->SetVisibility(true);
			State = ERRGullState::Telegraph;
			StateTime = 0.0f;
			if (URREventSubsystem* E = URREventSubsystem::Get(this))
			{
				E->OnGullTelegraph.Broadcast(DiveTarget, Telegraph);
				E->PromptOnce(TEXT("FirstGull"), LOCTEXT("PromptGull", "GULLS  \u00B7  STEP OUT OF THE RING"), DiveTarget + FVector(0, 0, 160), true);
			}
		}
		break;
	}
	case ERRGullState::Telegraph:
	{
		const float A = FMath::Clamp(StateTime / FMath::Max(Telegraph, 0.05f), 0.0f, 1.0f);
		Ring->SetWorldScale3D(FVector(FMath::Lerp(1.6f, 1.0f, A) * (1.0f + 0.06f * FMath::Sin(Clock * 30.0f))));
		FlyTowards(DiveTarget + FVector(0, 0, OrbitHeight + 80.0f), FlySpeed * 0.6f, DeltaSeconds);
		if (StateTime >= Telegraph)
		{
			State = ERRGullState::Dive;
			StateTime = 0.0f;
		}
		break;
	}
	case ERRGullState::Dive:
	{
		const FVector Goal = DiveTarget + FVector(0, 0, 55);
		FlyTowards(Goal, DiveSpeed, DeltaSeconds);
		if (FVector::Dist(GetActorLocation(), Goal) < 25.0f || StateTime > 2.0f)
		{
			Ring->SetVisibility(false);
			URREventSubsystem* E = URREventSubsystem::Get(this);
			if (E)
			{
				E->OnGullDive.Broadcast(DiveTarget, 1.0f);
			}
			TArray<AActor*> Targets;
			UGameplayStatics::GetAllActorsWithTag(this, TEXT("RR.Diveable"), Targets);
			for (AActor* T : Targets)
			{
				const FVector Feet = T->GetActorLocation();
				if (FVector::Dist2D(Feet, DiveTarget) <= HitRadius && FMath::Abs(Feet.Z - DiveTarget.Z) < 260.0f)
				{
					if (IRRKnockable* K = Cast<IRRKnockable>(T))
					{
						FVector Dir = (Feet - GetActorLocation()) * FVector(1, 1, 0);
						Dir = Dir.GetSafeNormal(UE_SMALL_NUMBER, -GetActorForwardVector());
						K->RR_Knockback(Dir * Knockback + FVector(0, 0, KnockUp), Stun);
						if (E)
						{
							E->OnPlayerHit.Broadcast(Feet, 1.0f);
						}
					}
				}
			}
			State = ERRGullState::Climb;
			StateTime = 0.0f;
			Cooldown = DiveInterval;
		}
		break;
	}
	}
}

#undef LOCTEXT_NAMESPACE
