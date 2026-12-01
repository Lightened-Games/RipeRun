// Copyright Ripe Run. All Rights Reserved.

#include "Player/RRPirateCharacter.h"
#include "Components/DecalComponent.h"
#include "Animation/RRPirateAnimInstance.h"
#include "Actors/RRThrownFruit.h"
#include "Components/RRBasketComponent.h"
#include "Components/RRPickerComponent.h"
#include "Components/RRPowerComponent.h"
#include "Components/RRGameFeelComponent.h"
#include "Data/RRMatchConfig.h"
#include "Feedback/RRFeedback.h"
#include "Framework/RREventSubsystem.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/OverlapResult.h"
#include "Animation/AnimSequence.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RipeRun.h"

#define LOCTEXT_NAMESPACE "RipeRun"

namespace
{
	FRRFollowerPart Follower(const TCHAR* Mesh, std::initializer_list<const TCHAR*> Materials)
	{
		FRRFollowerPart P;
		P.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(Mesh));
		for (const TCHAR* M : Materials)
		{
			P.Materials.Add(FCString::Strlen(M) ? TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(M)) : TSoftObjectPtr<UMaterialInterface>());
		}
		return P;
	}
	const TCHAR* UAL = TEXT("/Game/RipeRun/Characters/UAL/UAL1_Standard/SkeletalMeshes/");
}

ARRPirateCharacter::ARRPirateCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(34.0f, 90.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
	Move->MaxWalkSpeed = WalkSpeed;
	Move->JumpZVelocity = JumpZ;
	Move->AirControl = AirControl;
	Move->BrakingDecelerationWalking = 2200.0f;
	Move->BrakingDecelerationFalling = 0.0f;
	Move->MaxAcceleration = 2400.0f;
	// The small fork islands' beaches reach ~54 degrees: at the default 44.8 the pirate slid off Wreck Shoal into the sea.
	Move->SetWalkableFloorAngle(WalkableSlope);
	Move->GroundFriction = 8.0f;
	Move->bUseFlatBaseForFloorChecks = true;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->SetUsingAbsoluteLocation(true);
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bEnableCameraLag = false;
	CameraBoom->TargetArmLength = CameraDistance;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;

	Basket = CreateDefaultSubobject<URRBasketComponent>(TEXT("Basket"));
	Picker = CreateDefaultSubobject<URRPickerComponent>(TEXT("Picker"));
	Power = CreateDefaultSubobject<URRPowerComponent>(TEXT("Power"));
	GameFeel = CreateDefaultSubobject<URRGameFeelComponent>(TEXT("GameFeel"));

	auto Part = [this](const TCHAR* Name) {
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(GetMesh());
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	BasketMesh = Part(TEXT("BasketMesh"));
	Bandana = Part(TEXT("Bandana"));
	Cutlass = Part(TEXT("Cutlass"));
	IceBlock = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IceBlock"));
	IceBlock->SetupAttachment(RootComponent);
	IceBlock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	IceBlock->SetVisibility(false);
	PowerAura = CreateDefaultSubobject<UDecalComponent>(TEXT("PowerAura"));
	PowerAura->SetupAttachment(RootComponent);
	PowerAura->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -86.0f), FRotator(-90.0f, 0.0f, 0.0f));
	PowerAura->DecalSize = FVector(140.0f, 70.0f, 70.0f);
	PowerAura->SortOrder = 5;
	PowerAura->SetVisibility(false);

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -90.0f), FRotator(0.0f, MeshYaw, 0.0f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetReceivesDecals(false); // danger rings are ground decals: they must not paint the pirate

	BodyMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/RipeRun/Characters/UAL/UAL1_Standard/SkeletalMeshes/UAL1_Standard.UAL1_Standard")));
	InvisibleMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/RipeRun/Materials/MI_RR_Invisible.MI_RR_Invisible")));
	Followers = {
		Follower(TEXT("/Game/RipeRun/Characters/MCO/Male_Ranger/SkeletalMeshes/Male_Ranger_Body.Male_Ranger_Body"), {}),
		Follower(TEXT("/Game/RipeRun/Characters/MCO/Male_Ranger/SkeletalMeshes/Male_Ranger_Body_Belt_1.Male_Ranger_Body_Belt_1"), {}),
		Follower(TEXT("/Game/RipeRun/Characters/MCO/Male_Ranger/SkeletalMeshes/Male_Ranger_Body_Belt_2.Male_Ranger_Body_Belt_2"), {}),
		Follower(TEXT("/Game/RipeRun/Characters/MCO/Male_Ranger/SkeletalMeshes/Male_Ranger_Arms.Male_Ranger_Arms"), {}),
		Follower(TEXT("/Game/RipeRun/Characters/MCO/Male_Ranger/SkeletalMeshes/Male_Ranger_Arms_Bracer.Male_Ranger_Arms_Bracer"), {}),
		Follower(TEXT("/Game/RipeRun/Characters/MCO/Male_Ranger/SkeletalMeshes/Male_Ranger_Legs.Male_Ranger_Legs"), {}),
		Follower(TEXT("/Game/RipeRun/Characters/MCO/Male_Ranger/SkeletalMeshes/Male_Ranger_Feet_Boots.Male_Ranger_Feet_Boots"), {}),
		Follower(TEXT("/Game/RipeRun/Characters/UBC/Superhero_Male_FullBody/SkeletalMeshes/SuperHero_Male.SuperHero_Male"), { TEXT("/Game/RipeRun/Materials/MI_RR_PirateHead.MI_RR_PirateHead") }),
		Follower(TEXT("/Game/RipeRun/Characters/UBC/Superhero_Male_FullBody/SkeletalMeshes/Eyes.Eyes"), { TEXT("") }),
		Follower(TEXT("/Game/RipeRun/Characters/UBC/Superhero_Male_FullBody/SkeletalMeshes/Eyebrows.Eyebrows"), { TEXT("") }),
	};
	OutfitMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/RipeRun/Materials/MI_RR_PirateRanger.MI_RR_PirateRanger")));
	SkinMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/RipeRun/Materials/MI_RR_PirateHands.MI_RR_PirateHands")));
	// No cutlass (user, 2026-11-09: "remove the sword"); CutlassAsset stays empty, so nothing is attached.
	const TCHAR* ClipNames[] = { TEXT("Idle_Loop"), TEXT("Jog_Fwd_Loop"), TEXT("Walk_Loop"), TEXT("Jump_Start"), TEXT("Jump_Loop"), TEXT("Jump_Land"), TEXT("PickUp_Table"), TEXT("Interact"),
		TEXT("Hit_Chest"), TEXT("Swim_Idle_Loop"), TEXT("Fixing_Kneeling"), TEXT("Dance_Loop"), TEXT("Death01"), TEXT("Spell_Simple_Shoot"), TEXT("Spell_Simple_Enter") };
	for (const TCHAR* C : ClipNames)
	{
		Clips.Add(FName(C), TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(FString::Printf(TEXT("%sUAL1_Standard%s.UAL1_Standard%s"), UAL, C, C))));
	}
	BasketFruitOffsets = { FVector(-11.0f, -5.0f, 16.0f), FVector(-4.0f, 6.0f, 17.0f), FVector(4.0f, -6.0f, 17.0f), FVector(11.0f, 5.0f, 16.0f) };
	ThrownFruitClass = ARRThrownFruit::StaticClass();
	Tags.Add(TEXT("RR.Player"));
	Tags.Add(TEXT("RR.Diveable"));
}

URRPirateAnimInstance* ARRPirateCharacter::Anim() const
{
	return Cast<URRPirateAnimInstance>(GetMesh()->GetAnimInstance());
}

void ARRPirateCharacter::BeginPlay()
{
	Super::BeginPlay();
	bMeasure = FParse::Param(FCommandLine::Get(), TEXT("RRMeasure"));
	ControlYaw = CameraYaw; // controls stay route-relative even when a QA camera looks back at the pirate
	BaseControlYaw = ControlYaw;
	float Portrait = 0.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("RRPortrait="), Portrait))
	{
		CameraDistance = Portrait;
		CameraPitch = -8.0f;
		CameraYaw = 180.0f;
		FParse::Value(FCommandLine::Get(), TEXT("RRPortraitYaw="), CameraYaw); // QA: 0 looks at the back
		CameraLead = 0.0f;
		CameraFocusHeight = 40.0f;
	}
	FString DropAt;
	if (FParse::Value(FCommandLine::Get(), TEXT("RRDropAt="), DropAt, false))
	{
		// QA: drop the pirate at "x,y,z" and log where it settles (stepping stones must hold the player).
		TArray<FString> V;
		DropAt.ParseIntoArray(V, TEXT(","));
		if (V.Num() == 3)
		{
			const FVector At(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2]));
			FTimerHandle T0, T1;
			GetWorldTimerManager().SetTimer(T0, FTimerDelegate::CreateWeakLambda(this, [this, At]() { SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics); }), 1.0f, false);
			GetWorldTimerManager().SetTimer(T1, FTimerDelegate::CreateWeakLambda(this, [this, At]()
			{
				UE_LOG(LogTemp, Display, TEXT("[RipeRun] DropTest from %s settled at %s walking=%d"), *At.ToString(), *GetActorLocation().ToString(), GetCharacterMovement()->IsMovingOnGround() ? 1 : 0);
			}), 4.0f, false);
		}
	}
	FString CamOverride;
	if (FParse::Value(FCommandLine::Get(), TEXT("RRCam="), CamOverride, false))
	{
		// QA: fixed debug camera "x,y,z,pitch,yaw".
		TArray<FString> V;
		CamOverride.ParseIntoArray(V, TEXT(","));
		if (V.Num() == 5)
		{
			DebugCam = FTransform(FRotator(FCString::Atof(*V[3]), FCString::Atof(*V[4]), 0.0f), FVector(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2])));
			bDebugCam = true;
		}
	}
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = WalkSpeed;
	Move->JumpZVelocity = JumpZ;
	Move->AirControl = AirControl;
	Move->RotationRate = FRotator(0.0f, TurnRate, 0.0f);
	CameraBoom->TargetArmLength = CameraDistance;
	CameraBoom->SetWorldRotation(FRotator(CameraPitch, CameraYaw, 0.0f));
	Camera->SetFieldOfView(CameraFOV);
	CameraZ = GetActorLocation().Z;

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetRelativeRotation(FRotator(0.0f, MeshYaw, 0.0f));
	if (USkeletalMesh* SK = BodyMesh.LoadSynchronous())
	{
		Body->SetSkeletalMesh(SK);
	}
	Body->SetAnimInstanceClass(URRPirateAnimInstance::StaticClass());
	for (TPair<FName, TSoftObjectPtr<UAnimSequence>>& C : Clips)
	{
		C.Value.LoadSynchronous();
	}
	if (URRPirateAnimInstance* A = Anim())
	{
		A->IdleAnim = Clips.FindRef(TEXT("Idle_Loop")).Get();
		A->RunAnim = Clips.FindRef(TEXT("Jog_Fwd_Loop")).Get();
		A->WalkAnim = Clips.FindRef(TEXT("Walk_Loop")).Get();
		A->JumpStartAnim = Clips.FindRef(TEXT("Jump_Start")).Get();
		A->JumpLoopAnim = Clips.FindRef(TEXT("Jump_Loop")).Get();
		A->JumpLandAnim = Clips.FindRef(TEXT("Jump_Land")).Get();
	}
	// Hide the driver, then dress it with CC0 followers (outfit, head) on the leader pose.
	if (UMaterialInterface* Invisible = InvisibleMaterial.LoadSynchronous())
	{
		for (int32 S = 0; S < Body->GetNumMaterials(); ++S)
		{
			Body->SetMaterial(S, Invisible);
		}
	}
	Body->SetCastShadow(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	for (const FRRFollowerPart& P : Followers)
	{
		USkeletalMesh* FollowerMesh = P.Mesh.LoadSynchronous();
		if (!FollowerMesh)
		{
			UE_LOG(LogRipeRun, Warning, TEXT("[RipeRun] Missing follower %s"), *P.Mesh.ToString());
			continue;
		}
		USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(this);
		C->SetSkeletalMesh(FollowerMesh);
		for (int32 S = 0; S < P.Materials.Num(); ++S)
		{
			if (UMaterialInterface* Mat = P.Materials[S].LoadSynchronous())
			{
				C->SetMaterial(S, Mat);
			}
		}
		if (P.Materials.Num() == 0)
		{
			// By slot name: the outfit's cloth slot and the bare-skin (hands) slot.
			const TArray<FName> Slots = C->GetMaterialSlotNames();
			for (int32 S = 0; S < Slots.Num(); ++S)
			{
				const FString Slot = Slots[S].ToString();
				UMaterialInterface* Mat = Slot.Contains(TEXT("Regular_Male")) ? SkinMaterial.LoadSynchronous() : OutfitMaterial.LoadSynchronous();
				if (Mat)
				{
					C->SetMaterial(S, Mat);
				}
			}
		}
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(true);
		C->bCastDynamicShadow = true;
		C->bCastInsetShadow = true;
		C->SetupAttachment(Body);
		C->RegisterComponent();
		C->SetLeaderPoseComponent(Body);
		AddInstanceComponent(C);
	}
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("Basket")))
	{
		BasketMesh->SetStaticMesh(M);
		BasketMesh->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, BackBone);
		BasketMesh->SetRelativeLocationAndRotation(BasketOffset, BasketRotation);
		BasketMesh->SetRelativeScale3D(FVector(BasketScale, BasketScale, BasketScale * 2.4f)); // a deep back basket, not a tray
	}
	if (UStaticMesh* M = RRFeedback::FindMesh(this, HatMeshName))
	{
		Bandana->SetStaticMesh(M);
		if (UMaterialInterface* Mat = RRFeedback::FindMaterial(this, HatMaterialName)) { Bandana->SetMaterial(0, Mat); }
		Bandana->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, HeadBone);
		Bandana->SetRelativeLocationAndRotation(BandanaOffset, BandanaRotation);
		Bandana->SetRelativeScale3D(FVector(BandanaScale));
	}
	if (UStaticMesh* M = CutlassAsset.LoadSynchronous())
	{
		// Place it on the left hip in actor space while the pose is the bind pose, then weld it to the pelvis.
		Cutlass->SetStaticMesh(M);
		Cutlass->SetCastShadow(true);
		Cutlass->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		Cutlass->SetWorldTransform(FTransform(GetActorRotation().Quaternion() * CutlassActorRotation.Quaternion(), GetActorTransform().TransformPosition(CutlassActorOffset), FVector(CutlassScale)));
		Cutlass->AttachToComponent(Body, FAttachmentTransformRules::KeepWorldTransform, CutlassBone);
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Cutlass bounds %s"), *M->GetBoundingBox().ToString());
	}
	if (UStaticMesh* M = RRFeedback::FindMesh(this, TEXT("IceBlock")))
	{
		IceBlock->SetStaticMesh(M);
		if (UMaterialInterface* Mat = RRFeedback::FindMaterial(this, TEXT("Ice"))) { IceBlock->SetMaterial(0, Mat); }
	}
	for (int32 I = 0; I < BasketFruitOffsets.Num(); ++I)
	{
		UStaticMeshComponent* F = NewObject<UStaticMeshComponent>(this);
		F->SetupAttachment(BasketMesh);
		F->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		F->RegisterComponent();
		F->SetRelativeLocation(BasketFruitOffsets[I]);
		F->SetVisibility(false);
		AddInstanceComponent(F);
		BasketFruit.Add(F);
	}
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnBasketChanged.AddDynamic(this, &ARRPirateCharacter::HandleBasketChanged);
		E->OnDig.AddDynamic(this, &ARRPirateCharacter::HandleDig);
	}
	// Danger rings are ground decals: no part of the pirate (body, clothes, hat, basket, fruit) may take the paint.
	TArray<UPrimitiveComponent*> Parts;
	GetComponents<UPrimitiveComponent>(Parts);
	for (UPrimitiveComponent* Part : Parts)
	{
		Part->SetReceivesDecals(false);
	}
	RR_SetLocked(true);
}

void ARRPirateCharacter::Key(FName Id)
{
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnKey.Broadcast(Id);
	}
}

void ARRPirateCharacter::PlayClip(FName Clip, bool bLoop, float Rate, bool bUpperBody)
{
	if (URRPirateAnimInstance* A = Anim())
	{
		A->PlayAction(Clips.FindRef(Clip).Get(), bLoop, Rate, bUpperBody);
	}
	if (!bLoop)
	{
		const UAnimSequence* S = Clips.FindRef(Clip).Get();
		ActionLeft = S ? S->GetPlayLength() / FMath::Max(Rate, 0.05f) : 0.5f;
	}
	else
	{
		ActionLeft = -1.0f;
	}
}

void ARRPirateCharacter::RR_SetLocked(bool bInLocked)
{
	bLocked = bInLocked;
	if (bLocked)
	{
		MoveAxis = FVector2D::ZeroVector;
		GetCharacterMovement()->StopMovementImmediately();
	}
}

void ARRPirateCharacter::RR_Celebrate(bool bWon)
{
	RR_SetLocked(true);
	PlayClip(bWon ? TEXT("Dance_Loop") : TEXT("Death01"), bWon, 1.0f);
}

void ARRPirateCharacter::RR_JumpPressed()
{
	Key(TEXT("Jump"));
	if (bLocked || bInSea || StunLeft > 0.0f || Power->BlocksJump() || Power->IsFrozen() || Power->IsDrifting())
	{
		return;
	}
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Move->IsMovingOnGround())
	{
		Jump();
		return;
	}
	// Coyote time: a jump pressed just after running off an edge still counts.
	if (Move->IsFalling() && GroundedClock <= CoyoteTime && Move->Velocity.Z <= 0.0f && JumpCurrentCount == 0)
	{
		LaunchCharacter(FVector(0.0f, 0.0f, Move->JumpZVelocity), false, true);
		GroundedClock = CoyoteTime + 1.0f;
		OnJumped_Implementation();
		return;
	}
	JumpBufferLeft = JumpBufferTime; // pressed a moment early: jump on touchdown
}

void ARRPirateCharacter::RR_JumpReleased()
{
	StopJumping();
}

void ARRPirateCharacter::RR_Pick()
{
	Key(TEXT("Pick"));
	if (bLocked || bInSea || Power->IsFrozen())
	{
		return;
	}
	if (Picker->TryPick())
	{
		PlayClip(TEXT("Interact"), false, 1.7f, true);
	}
	else
	{
		RRFeedback::Sound2D(this, TEXT("Nope"), 0.5f);
	}
}

void ARRPirateCharacter::RR_Eat()
{
	Key(TEXT("Eat"));
	if (bLocked || bInSea || Power->IsFrozen())
	{
		return;
	}
	const int32 Slot = Basket->GetSelected();
	const ERRRipeBand Band = Basket->BandOf(Slot);
	FRRBasketSlot Fruit;
	if (!Basket->Remove(Slot, Fruit))
	{
		RRFeedback::Sound2D(this, TEXT("Nope"), 0.5f);
		if (URREventSubsystem* E = URREventSubsystem::Get(this))
		{
			E->OnNotice.Broadcast(LOCTEXT("EmptySlot", "EMPTY SLOT  \u00B7  1-4 TO CHOOSE"), false);
		}
		return;
	}
	const ERRRipeBand UseBand = Fruit.Type == ERRFruitType::Golden ? ERRRipeBand::Ripe : Band;
	const FRRFruitPowerRow* Row = Power->Eat(Fruit.Type, UseBand);
	PlayClip(TEXT("Spell_Simple_Enter"), false, 1.6f, true);
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnEaten.Broadcast(Fruit.Type, UseBand, GetActorLocation(), Row ? Row->Duration : 0.0f);
	}
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Ate %s at ripeness %.2f (%s) at X=%.0f"), *RRFruit::TypeName(Fruit.Type).ToString(), Fruit.Ripeness, *RRFruit::BandName(UseBand).ToString(), GetActorLocation().X);
}

void ARRPirateCharacter::RR_Toss()
{
	Key(TEXT("Toss"));
	if (bLocked || bInSea || Power->IsFrozen())
	{
		return;
	}
	FRRBasketSlot Fruit;
	if (!Basket->Remove(Basket->GetSelected(), Fruit))
	{
		RRFeedback::Sound2D(this, TEXT("Nope"), 0.5f);
		return;
	}
	const FVector Fwd = GetActorForwardVector();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.Owner = this;
	if (ARRThrownFruit* T = GetWorld()->SpawnActor<ARRThrownFruit>(ThrownFruitClass, GetActorLocation() + Fwd * 40.0f + FVector(0, 0, 50), FRotator::ZeroRotator, P))
	{
		T->Launch(Fruit.Type, Fruit.Ripeness, Fwd * TossSpeed + FVector(0, 0, TossUp));
	}
	PlayClip(TEXT("Spell_Simple_Shoot"), false, 1.6f, true);
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnTossed.Broadcast(GetActorLocation(), 1.0f);
	}
}

void ARRPirateCharacter::RR_SelectSlot(int32 Slot)
{
	Key(TEXT("Slot"));
	Basket->Select(Slot);
}

void ARRPirateCharacter::RR_CycleSlot(int32 Direction)
{
	Key(TEXT("Slot"));
	Basket->Cycle(Direction);
}

void ARRPirateCharacter::RR_Knockback(const FVector& Velocity, float StunSeconds)
{
	if (bInSea)
	{
		return;
	}
	LaunchCharacter(Velocity, true, true);
	StunLeft = FMath::Max(StunLeft, StunSeconds);
	PlayClip(TEXT("Hit_Chest"), false, 1.4f);
}

void ARRPirateCharacter::RR_Launch(const FVector& Velocity)
{
	if (bInSea)
	{
		return;
	}
	LaunchCharacter(Velocity, false, true);
}

void ARRPirateCharacter::RR_Hold(float Seconds)
{
	if (bInSea)
	{
		return;
	}
	HoldLeft = FMath::Max(HoldLeft, Seconds);
	StunLeft = FMath::Max(StunLeft, Seconds);
	GetCharacterMovement()->StopMovementImmediately();
	PlayClip(TEXT("Hit_Chest"), false, 1.0f);
}

int32 ARRPirateCharacter::RR_SmashHits() const
{
	return Power ? Power->SmashHits() : 0;
}

ERRFruitType ARRPirateCharacter::RR_ActivePower() const
{
	return Power ? Power->GetType() : ERRFruitType::None;
}

void ARRPirateCharacter::RR_EnterSea()
{
	bInSea = true;
	Power->Cancel();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->DisableMovement();
	const FVector L = GetActorLocation();
	SetActorLocation(FVector(L.X, L.Y, -55.0f));
	PlayClip(TEXT("Swim_Idle_Loop"), true, 1.0f);
}

void ARRPirateCharacter::RR_RespawnAt(const FVector& Location)
{
	bInSea = false;
	StunLeft = 0.0f;
	Power->Cancel();
	TeleportTo(Location, FRotator::ZeroRotator, false, true);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->Velocity = FVector::ZeroVector;
	Move->SetMovementMode(MOVE_Falling);
	CameraZ = Location.Z;
	if (URRPirateAnimInstance* A = Anim())
	{
		A->StopAction();
	}
}

void ARRPirateCharacter::FellOutOfWorld(const UDamageType& DmgType)
{
	// The GameMode turns the sea (and KillZ) into a counted fall + checkpoint respawn; never destroy the pirate.
	UE_LOG(LogRipeRun, Verbose, TEXT("[RipeRun] Fell below KillZ at %s"), *GetActorLocation().ToString());
	GetCharacterMovement()->StopMovementImmediately();
}

void ARRPirateCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float Speed = -GetCharacterMovement()->Velocity.Z;
	const FVector Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnLanded.Broadcast(Feet, FMath::Max(Speed, 0.0f));
	}
	if (URRPirateAnimInstance* A = Anim())
	{
		A->NotifyLanded();
	}
	if (bMeasure && JumpClock >= 0.0f)
	{
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] MEASURE power=%s jump dist=%.0f air=%.2fs from=(%.0f,%.0f,%.0f) to=(%.0f,%.0f,%.0f)"),
			*RRFruit::TypeName(Power->GetType()).ToString(), FVector::Dist2D(JumpFrom, Feet), JumpClock, JumpFrom.X, JumpFrom.Y, JumpFrom.Z, Feet.X, Feet.Y, Feet.Z);
	}
	JumpClock = -1.0f;
}

void ARRPirateCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	JumpFrom = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	JumpClock = 0.0f;
	// Aimed leap (Spring): a forward arc instead of a tall pop.
	if (const float Leap = Power->GetLeapForward(); Leap > 0.0f)
	{
		UCharacterMovementComponent* Move = GetCharacterMovement();
		const FVector Flat = Move->Velocity * FVector(1, 1, 0);
		// Leap where the stick points (a sidestep just before the jump no longer skews the arc); else along the run.
		const FVector Stick = FRotator(0.0f, ControlYaw, 0.0f).RotateVector(FVector(MoveAxis.Y, MoveAxis.X, 0.0f));
		const FVector Dir = Stick.SizeSquared() > 0.09f ? Stick.GetSafeNormal() : (Flat.SizeSquared() > 100.0f ? Flat.GetSafeNormal() : GetActorForwardVector());
		const FVector Boost = Dir * FMath::Max(Flat.Size(), Leap * CarryLoad(JumpWeightPerFruit));
		Move->Velocity = FVector(Boost.X, Boost.Y, Move->Velocity.Z);
	}
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnJumped.Broadcast(JumpFrom, GetCharacterMovement()->JumpZVelocity / FMath::Max(JumpZ, 1.0f));
	}
}

void ARRPirateCharacter::HandleBasketChanged()
{
	UpdateBasketFruit();
}

void ARRPirateCharacter::HandleDig(FVector Location, float Seconds)
{
	RR_SetLocked(true);
	const FVector To = (Location - GetActorLocation()) * FVector(1, 1, 0);
	if (!To.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.0f, To.Rotation().Yaw, 0.0f));
	}
	PlayClip(TEXT("Fixing_Kneeling"), true, 1.3f);
}

void ARRPirateCharacter::UpdateBasketFruit()
{
	for (int32 I = 0; I < BasketFruit.Num(); ++I)
	{
		UStaticMeshComponent* F = BasketFruit[I];
		if (!F)
		{
			continue;
		}
		if (I >= Basket->Num() || Basket->IsEmptySlot(I))
		{
			F->SetVisibility(false);
			continue;
		}
		const FRRBasketSlot& S = Basket->GetSlot(I);
		const FString Name = FString::Printf(TEXT("Fruit_%s"), *RRFruit::TypeName(S.Type).ToString());
		F->SetStaticMesh(RRFeedback::FindMesh(this, FName(*Name)));
		if (UMaterialInterface* Mat = RRFeedback::FindMaterial(this, FName(*Name)))
		{
			UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(F->GetMaterial(0));
			if (!MID || MID->Parent != Mat)
			{
				MID = F->CreateDynamicMaterialInstance(0, Mat);
			}
			if (MID)
			{
				MID->SetScalarParameterValue(TEXT("Ripeness"), S.Ripeness);
			}
		}
		F->SetRelativeScale3D(FVector(BasketFruitScale / FMath::Max(BasketScale, 0.05f) * 0.55f));
		F->SetVisibility(true);
	}
}

void ARRPirateCharacter::RR_Look(const FVector2D& DeltaDegrees)
{
	LookWant.X += DeltaDegrees.X;
	LookWant.Y = FMath::Clamp(LookWant.Y + DeltaDegrees.Y, LookPitchDown, LookPitchUp);
}

void ARRPirateCharacter::UpdateCamera(float Dt)
{
	if (bDebugCam)
	{
		CameraBoom->TargetArmLength = 0.0f;
		CameraBoom->SetWorldLocationAndRotation(DebugCam.GetLocation(), DebugCam.Rotator());
		return;
	}
	const FVector Loc = GetActorLocation();
	// Vertical follow is soft (a big bounce should not yank the frame) and never drops below the sea line.
	const float TargetZ = FMath::Max(Loc.Z, 40.0f);
	CameraZ = FMath::FInterpTo(CameraZ, TargetZ, Dt, TargetZ < CameraZ ? CameraZDropLag : CameraZLag);
	CameraZ = FMath::Clamp(CameraZ, TargetZ - CameraZMaxGap, TargetZ + CameraZMaxGap);
	// Mouse look: ease toward what the mouse asked for; WASD turns with the camera.
	LookNow.X = FMath::FInterpTo(LookNow.X, LookWant.X, Dt, LookSmoothing);
	LookNow.Y = FMath::FInterpTo(LookNow.Y, LookWant.Y, Dt, LookSmoothing);
	ControlYaw = BaseControlYaw + LookNow.X;
	const FVector Lead = FRotator(0.0f, CameraYaw + LookNow.X, 0.0f).Vector() * CameraLead;
	const FVector Want(Loc.X + Lead.X, Loc.Y + Lead.Y, CameraZ + CameraFocusHeight);
	const FVector Cur = CameraBoom->GetComponentLocation();
	const FVector Next(FMath::FInterpTo(Cur.X, Want.X, Dt, CameraLag), FMath::FInterpTo(Cur.Y, Want.Y, Dt, CameraLag), Want.Z);
	CameraBoom->SetWorldLocation(Next);
	// Action camera: big leaps and glides pull back and swing to the side so the gap and the landing read.
	const UCharacterMovementComponent* Mv = GetCharacterMovement();
	const float FlatSpeed = Mv->Velocity.Size2D();
	const bool bAction = Mv->IsFalling() && AirClock > ActionCamMinAir && (Power->IsGliding() || FlatSpeed > ActionCamMinSpeed);
	ActionAlpha = FMath::FInterpTo(ActionAlpha, bAction ? 1.0f : 0.0f, Dt, ActionCamBlendSpeed);
	const float E = ActionAlpha * ActionAlpha * (3.0f - 2.0f * ActionAlpha);
	const FRotator ArmRot(CameraPitch + LookNow.Y + ActionCamPitch * E, CameraYaw + LookNow.X + ActionCamYaw * E, 0.0f);
	const float WantArm = CameraDistance + ActionCamDistance * E;
	// Canopy clearance: shorten the arm in front of any tree canopy between the player and the camera (fast in, slow out).
	float Clear = WantArm;
	FHitResult Hit;
	const FVector Pivot = CameraBoom->GetComponentLocation();
	// A pivot already inside a canopy (the blowhole throws the pirate up into the shelf tree) must not pull the camera in:
	// that parked it inside the leaves (user 2026-11-14). Only canopies between the player and the camera shorten the arm.
	if (GetWorld()->SweepSingleByChannel(Hit, Pivot, Pivot - ArmRot.Vector() * WantArm, FQuat::Identity, ECC_GameTraceChannel1,
		FCollisionShape::MakeSphere(CanopyProbeRadius), FCollisionQueryParams(SCENE_QUERY_STAT(RRCanopyCam), false, this)) && !Hit.bStartPenetrating)
	{
		Clear = FMath::Max(CanopyMinArm, Hit.Distance);
	}
	if (CanopyArm < 0.0f) { CanopyArm = Clear; }
	CanopyArm = FMath::FInterpTo(CanopyArm, Clear, Dt, Clear < CanopyArm ? CanopyPullInSpeed : CanopyReleaseSpeed);
	CameraBoom->TargetArmLength = FMath::Min(WantArm, CanopyArm);
	CameraBoom->SetWorldRotation(ArmRot);
	Camera->SetFieldOfView(CameraFOV + ActionCamFOV * E + SpeedFOV * FMath::Clamp(FlatSpeed / FMath::Max(WalkSpeed, 1.0f), 0.0f, 1.0f));
}

float ARRPirateCharacter::CarryLoad(float PerFruit) const
{
	int32 Carried = 0;
	for (int32 I = 0; I < Basket->Num(); ++I)
	{
		if (!Basket->IsEmptySlot(I))
		{
			++Carried;
		}
	}
	return FMath::Max(0.2f, 1.0f - PerFruit * Carried);
}

void ARRPirateCharacter::UpdateMovementModifiers(float Dt)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	// Basket weight and the active power, applied every frame (the power only sets its multipliers).
	Move->MaxWalkSpeed = WalkSpeed * Power->GetSpeedMul() * CarryLoad(WeightPerFruit);
	Move->JumpZVelocity = JumpZ * Power->GetJumpMul() * CarryLoad(JumpWeightPerFruit);
	const bool bFallingDown = Move->IsFalling() && Move->Velocity.Z < 0.0f && !Power->IsGliding();
	Move->GravityScale = Power->GetGravityScale() * (bFallingDown ? FallGravityMul : 1.0f);
	if (Move->IsMovingOnGround())
	{
		GroundedClock = 0.0f;
		if (JumpBufferLeft > 0.0f && !bLocked && !bInSea)
		{
			JumpBufferLeft = 0.0f;
			Jump();
		}
	}
	else
	{
		GroundedClock += Dt;
	}
	JumpBufferLeft = FMath::Max(0.0f, JumpBufferLeft - Dt);
	AirClock = Move->IsFalling() ? AirClock + Dt : 0.0f;
}

void ARRPirateCharacter::UpdateFootGrounding(float Dt)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	float Target = 0.0f;
	if (Move->IsMovingOnGround() && !bInSea)
	{
		// Trace straight down under the root: on slopes the capsule sits on its rim, so the feet would hover.
		// Climbing, the uphill foot sank into the sand (user 2026-11-14): sample under the root and a stride ahead and
		// behind, and rest the feet on the highest of them, so neither foot ends up below the surface.
		const FVector L = GetActorLocation();
		const FVector Fwd = GetActorForwardVector() * FootProbeStride;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(RRFeet), true, this);
		float Highest = -TNumericLimits<float>::Max();
		for (const FVector& O : { FVector::ZeroVector, Fwd, -Fwd })
		{
			FHitResult Hit;
			const FVector P = L + O;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, P + FVector(0, 0, 40.0f), P - FVector(0.0f, 0.0f, Half + MaxFootDrop + 10.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Q))
			{
				Highest = FMath::Max(Highest, Hit.ImpactPoint.Z);
			}
		}
		if (Highest > -TNumericLimits<float>::Max())
		{
			const float Feet = L.Z - Half;
			Target = FMath::Clamp(Highest - Feet - SoleSink, -MaxFootDrop, FootMaxRaise);
		}
	}
	MeshGroundOffset = FMath::FInterpTo(MeshGroundOffset, Target, Dt, FootGroundSpeed);
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -Half + MeshGroundOffset));
}

void ARRPirateCharacter::TrySmash(float Dt)
{
	SmashClock -= Dt;
	const int32 Hits = Power->SmashHits();
	if (Hits <= 0 || SmashClock > 0.0f)
	{
		return;
	}
	TArray<FOverlapResult> Over;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(RRSmash), false, this);
	const FVector At = GetActorLocation() + GetActorForwardVector() * SmashReach * 0.6f;
	GetWorld()->OverlapMultiByObjectType(Over, At, FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllStaticObjects), FCollisionShape::MakeSphere(SmashReach), Q);
	for (const FOverlapResult& O : Over)
	{
		if (IRRSmashable* S = Cast<IRRSmashable>(O.GetActor()))
		{
			if (!S->RR_IsBroken())
			{
				S->RR_Smash(Hits, this, GetActorForwardVector());
				SmashClock = SmashCooldown;
				PlayClip(TEXT("Hit_Chest"), false, 1.8f, true);
				// One iron fruit breaks one barricade's worth; a green one cracks it and is spent.
				Power->Cancel();
				return;
			}
		}
	}
}

void ARRPirateCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateCamera(DeltaSeconds);
	if (JumpClock >= 0.0f)
	{
		JumpClock += DeltaSeconds;
	}
	StunLeft = FMath::Max(0.0f, StunLeft - DeltaSeconds);
	if (HoldLeft > 0.0f)
	{
		// Snap trap: pinned where the jaws closed.
		HoldLeft -= DeltaSeconds;
		GetCharacterMovement()->Velocity *= FVector(0.0f, 0.0f, 1.0f);
	}
	if (ActionLeft > 0.0f)
	{
		ActionLeft -= DeltaSeconds;
		if (ActionLeft <= 0.0f)
		{
			if (URRPirateAnimInstance* A = Anim())
			{
				A->StopAction();
			}
		}
	}
	UpdateMovementModifiers(DeltaSeconds);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	// Movement: world-relative on the fixed-yaw camera (W = along the route).
	if (!bLocked && !bInSea && StunLeft <= 0.0f && !Power->IsFrozen() && !Power->IsDrifting())
	{
		const float Scale = Power->ControlScale();
		const FRotator Yaw(0.0f, ControlYaw, 0.0f);
		const FVector In = Yaw.RotateVector(FVector(MoveAxis.Y, MoveAxis.X, 0.0f)).GetClampedToMaxSize(1.0f);
		AddMovementInput(In, Scale);
	}
	if (URRPirateAnimInstance* A = Anim())
	{
		A->GroundSpeed = GetVelocity().Size2D();
		A->bInAir = Move->IsFalling() && !bInSea;
	}
	// Frozen backfire: ice block around the pirate.
	const bool bFrozen = Power->IsFrozen();
	if (bFrozen != bWasFrozen)
	{
		bWasFrozen = bFrozen;
		IceBlock->SetVisibility(bFrozen);
		if (!bFrozen && Move->MovementMode == MOVE_None && !bInSea)
		{
			Move->SetMovementMode(MOVE_Falling);
		}
	}
	// Ring of the active power's colour at the feet while it runs.
	PowerAura->SetVisibility(Power->IsActive() && !bFrozen);
	if (Power->IsActive())
	{
		const float Left = Power->GetTimeLeft() / FMath::Max(Power->GetDuration(), 0.01f);
		PowerAura->SetRelativeScale3D(FVector(1.0f, 0.8f + 0.35f * Left, 0.8f + 0.35f * Left));
		if (!AuraMID)
		{
			if (UMaterialInterface* DM = RRFeedback::FindMaterial(this, TEXT("DangerDecal")))
			{
				AuraMID = UMaterialInstanceDynamic::Create(DM, this);
				AuraMID->SetScalarParameterValue(TEXT("Fill"), 0.0f);
				PowerAura->SetDecalMaterial(AuraMID);
			}
		}
		if (AuraMID && AuraType != Power->GetType())
		{
			// The power's colour comes from its Aura_<Fruit> material.
			AuraType = Power->GetType();
			const FString Mat = FString::Printf(TEXT("Aura_%s"), *RRFruit::TypeName(AuraType).ToString());
			FLinearColor C(1.0f, 0.75f, 0.2f);
			if (UMaterialInterface* Src = RRFeedback::FindMaterial(this, FName(*Mat)))
			{
				Src->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), C);
			}
			AuraMID->SetVectorParameterValue(TEXT("Color"), C);
			AuraMID->SetScalarParameterValue(TEXT("Strength"), 2.6f);
		}
	}
	TrySmash(DeltaSeconds);
	UpdateFootGrounding(DeltaSeconds);
	// Basket fruit ripen visibly on the back.
	for (int32 I = 0; I < BasketFruit.Num() && I < Basket->Num(); ++I)
	{
		if (!Basket->IsEmptySlot(I))
		{
			if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(BasketFruit[I]->GetMaterial(0)))
			{
				MID->SetScalarParameterValue(TEXT("Ripeness"), Basket->GetSlot(I).Ripeness);
			}
		}
	}
	// Footsteps: dust + sound every stride (sand or ice).
	const float Speed = GetVelocity().Size2D();
	if (Move->IsMovingOnGround() && Speed > 60.0f)
	{
		StepAccum += Speed * DeltaSeconds;
		if (StepAccum >= StepDistance)
		{
			StepAccum -= StepDistance;
			const AActor* Floor = Move->CurrentFloor.HitResult.GetActor();
			const bool bIce = Floor && Floor->ActorHasTag(TEXT("RR.Ice"));
			if (URREventSubsystem* E = URREventSubsystem::Get(this))
			{
				E->OnFootstep.Broadcast(GetActorLocation() - FVector(0, 0, 88.0f), bIce ? 1.0f : 0.0f);
			}
		}
	}
	else
	{
		StepAccum = StepDistance * 0.5f;
	}
}

#undef LOCTEXT_NAMESPACE
