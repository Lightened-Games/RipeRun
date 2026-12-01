// Copyright Ripe Run. All Rights Reserved.

#include "Framework/RRGameMode.h"
#include "Framework/RRPlayerController.h"
#include "Framework/RREventSubsystem.h"
#include "Framework/RRAutoplayComponent.h"
#include "Player/RRPirateCharacter.h"
#include "Data/RRMatchConfig.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "Components/PrimitiveComponent.h"
#include "RipeRun.h"
#include "FactoryKit/FactoryFlowSubsystem.h"
#include "Actors/RRCannonShip.h"

#define LOCTEXT_NAMESPACE "RipeRun"

namespace
{
	int32 GMatchesPlayed = 0;
}

ARRGameMode::ARRGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	DefaultPawnClass = ARRPirateCharacter::StaticClass();
	PlayerControllerClass = ARRPlayerController::StaticClass();
	ConfigAsset = TSoftObjectPtr<URRMatchConfig>(FSoftObjectPath(TEXT("/Game/RipeRun/Data/DA_RR_Match.DA_RR_Match")));
}

const URRMatchConfig* ARRGameMode::RR_Config() const
{
	return Config ? Config.Get() : GetDefault<URRMatchConfig>();
}

int32 ARRGameMode::RR_NumIslands() const
{
	const IRRCourse* C = Course();
	return C ? C->RR_NumIslands() : 5;
}

IRRCourse* ARRGameMode::Course() const
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (IRRCourse* C = Cast<IRRCourse>(*It))
		{
			return C;
		}
	}
	return nullptr;
}

void ARRGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// Load the config before any actor's BeginPlay (the island builder reads its tables).
	Config = ConfigAsset.LoadSynchronous();
}

void ARRGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (!Config)
	{
		Config = ConfigAsset.LoadSynchronous();
	}
	if (!Config)
	{
		UE_LOG(LogRipeRun, Error, TEXT("[RipeRun] Match config %s missing; using defaults"), *ConfigAsset.ToString());
	}
	const URRMatchConfig* C = RR_Config();
	if (AWorldSettings* WS = GetWorldSettings())
	{
		WS->KillZ = C->KillZ;
	}
	TimeLeft = C->RoundSeconds;
	int32 Seed = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("RRSeed="), Seed))
	{
		FMath::RandInit(Seed + GMatchesPlayed);
	}
	FString Shots;
	if (FParse::Value(FCommandLine::Get(), TEXT("RRShots="), Shots, false))
	{
		TArray<FString> Parts;
		Shots.Replace(TEXT("\""), TEXT("")).ParseIntoArray(Parts, TEXT(","));
		for (const FString& P : Parts)
		{
			ShotTimes.Add(FCString::Atof(*P));
		}
		ShotTimes.Sort();
	}
	bEventShots = FParse::Param(FCommandLine::Get(), TEXT("RREventShots"));
	bExitAfter = FParse::Param(FCommandLine::Get(), TEXT("RRExit")) || FParse::Param(FCommandLine::Get(), TEXT("autoplayexit"));
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnEaten.AddDynamic(this, &ARRGameMode::HandleEaten);
		E->OnPlayerHit.AddDynamic(this, &ARRGameMode::HandleHit);
		if (bEventShots)
		{
			E->OnPrompt.AddDynamic(this, &ARRGameMode::HandleEventShot);
		}
	}
	// Cannon ships are placed by the island chain (DT_RR_Placements, kind Ship): three ships, each covering a stretch.
	// No engine screen messages over the film ("Preparing Shaders", etc.; design guide 2.10).
	if (GEngine)
	{
		GEngine->Exec(GetWorld(), TEXT("DisableAllScreenMessages"));
	}
	CheckCommandLineAutoplay();
	SetState(ERRMatchState::Ready);
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Match %d ready: %.0f s tide, %d falls, autoplay=%d"), GMatchesPlayed + 1, TimeLeft, C->MaxSeaFalls, bAutoplayActive ? 1 : 0);
}

void ARRGameMode::CheckCommandLineAutoplay()
{
	if (FParse::Param(FCommandLine::Get(), TEXT("autoplay")))
	{
		UE_LOG(LogRipeRun, Warning, TEXT("Autoplay mode requested via command line."));
		bAutoplayActive = true;
		SetupAutoplayController();
	}
}

void ARRGameMode::SetupAutoplayController()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	URRAutoplayComponent* Bot = PC->FindComponentByClass<URRAutoplayComponent>();
	if (!Bot)
	{
		Bot = NewObject<URRAutoplayComponent>(PC, TEXT("Autoplay"));
		Bot->RegisterComponent();
	}
	Bot->Activate(true);
}

void ARRGameMode::SetState(ERRMatchState NewState, ERRDefeatReason NewReason)
{
	State = NewState;
	Reason = NewReason;
	StateTime = 0.0f;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	IRRPlayerInput* Avatar = PC ? Cast<IRRPlayerInput>(PC->GetPawn()) : nullptr;
	if (Avatar)
	{
		Avatar->RR_SetLocked(NewState != ERRMatchState::Active);
		if (NewState == ERRMatchState::Victory || NewState == ERRMatchState::Defeat)
		{
			Avatar->RR_Celebrate(NewState == ERRMatchState::Victory);
		}
	}
	Timeline.Add(FString::Printf(TEXT("{\"t\":%.2f,\"state\":%d}"), Elapsed, (int32)NewState));
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnMatchState.Broadcast(State, Reason);
	}
	if (NewState == ERRMatchState::Victory || NewState == ERRMatchState::Defeat)
	{
		const TCHAR* Result = NewState == ERRMatchState::Victory ? TEXT("VICTORY") : TEXT("DEFEAT");
		const TCHAR* Why = NewReason == ERRDefeatReason::LostAtSea ? TEXT("lost at sea") : (NewReason == ERRDefeatReason::TideCameIn ? TEXT("tide came in") : TEXT("treasure"));
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Match ended: %s (%s) t=%.1f timeLeft=%.1f falls=%d eaten=%d ripeEats=%d island=%d/%d coins=%d/%d stars=%d"),
			Result, Why, Elapsed, TimeLeft, Falls, FruitEaten, RipeEats, BestIsland + 1, RR_NumIslands(), Coins, RR_TotalCoins(), RR_Stars());
		++GMatchesPlayed;
		WriteTelemetry();
		EndClock = 0.0f;
		if (UFactoryFlowSubsystem* Flow = UFactoryFlowSubsystem::Get(this))
		{
			Flow->PlayEnding(NewState == ERRMatchState::Victory, PC ? PC->GetPawn() : nullptr);
		}
	}
}

void ARRGameMode::RR_RequestRestart()
{
	if (State == ERRMatchState::Victory || State == ERRMatchState::Defeat)
	{
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Restart"));
		ReloadForRestart();
	}
}

float ARRGameMode::RR_TideZ() const
{
	const URRMatchConfig* C = RR_Config();
	return C->TideRise * FMath::Clamp(1.0f - TimeLeft / FMath::Max(C->RoundSeconds, 1.0f), 0.0f, 1.0f);
}

void ARRGameMode::HandleFlowStart()
{
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Flow start: countdown"));
	bWaitingForFlow = false;
	StateTime = 0.0f;
	CountdownShown = -1;
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnMatchState.Broadcast(State, Reason); // the HUD re-arms its banner for the countdown
	}
}

void ARRGameMode::ReloadForRestart()
{
	if (UFactoryFlowSubsystem* Flow = UFactoryFlowSubsystem::Get(this))
	{
		Flow->MarkRestart(); // the next load skips the start screen and intro
	}
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)), true);
}

void ARRGameMode::RR_AddTime(float Seconds)
{
	if (State == ERRMatchState::Active)
	{
		TimeLeft += Seconds;
	}
}

void ARRGameMode::RR_ReportDig(float DigSeconds)
{
	if (State != ERRMatchState::Active || bDigging)
	{
		return;
	}
	bDigging = true;
	DigLeft = DigSeconds;
	Timeline.Add(FString::Printf(TEXT("{\"t\":%.2f,\"event\":\"dig\"}"), Elapsed));
}

void ARRGameMode::HandleHit(FVector Location, float Strength)
{
	// Every hit costs a life (cannon, crab, rolling barrel, snap trap, gull); a short grace makes one blast one hit.
	if (State != ERRMatchState::Active || bRespawning || bDigging || HitGrace > 0.0f)
	{
		return;
	}
	const URRMatchConfig* C = RR_Config();
	HitGrace = C->HitGraceSeconds;
	++Falls;
	Timeline.Add(FString::Printf(TEXT("{\"t\":%.2f,\"hit\":%d}"), Elapsed, Falls));
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Hit: life %d/%d lost (t=%.1f)"), Falls, C->MaxSeaFalls, Elapsed);
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		const int32 Left = C->MaxSeaFalls - Falls;
		E->OnNotice.Broadcast(Left > 0 ? FText::Format(NSLOCTEXT("RipeRun", "HitLeft", "HIT  \u00B7  {0} LIVES LEFT"), FText::AsNumber(Left)) : NSLOCTEXT("RipeRun", "HitOut", "OUT OF LIVES"), true);
	}
	if (Falls >= C->MaxSeaFalls)
	{
		SetState(ERRMatchState::Defeat, ERRDefeatReason::LostAtSea);
	}
}

void ARRGameMode::RR_AddCoin(const FVector& Location)
{
	if (State != ERRMatchState::Active)
	{
		return;
	}
	++Coins;
	Timeline.Add(FString::Printf(TEXT("{\"t\":%.2f,\"coin\":%d}"), Elapsed, Coins));
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Doubloon %d/%d"), Coins, RR_TotalCoins());
}

int32 ARRGameMode::RR_TotalCoins() const
{
	const IRRCourse* C = Course();
	return C ? C->RR_TotalCoins() : 0;
}

int32 ARRGameMode::RR_Stars() const
{
	if (State != ERRMatchState::Victory)
	{
		return 0;
	}
	const int32 Total = RR_TotalCoins();
	return 1 + ((Total > 0 && Coins >= FMath::CeilToInt(Total * StarCoinShare)) ? 1 : 0) + (Falls == 0 ? 1 : 0);
}

void ARRGameMode::HandleEaten(ERRFruitType Type, ERRRipeBand Band, FVector Location, float Duration)
{
	++FruitEaten;
	if (Band == ERRRipeBand::Ripe)
	{
		++RipeEats;
	}
	Timeline.Add(FString::Printf(TEXT("{\"t\":%.2f,\"eat\":\"%s\",\"band\":\"%s\",\"x\":%.0f}"), Elapsed, *RRFruit::TypeName(Type).ToString(), *RRFruit::BandName(Band).ToString(), Location.X));
}

void ARRGameMode::HandleEventShot(FName PromptId, FText Text, FVector WorldLocation, bool bDanger)
{
	// Capture the frame after the prompt has faded in.
	FTimerHandle H;
	const FString Tag = PromptId.ToString();
	GetWorldTimerManager().SetTimer(H, [this, Tag]() { TakeShot(TEXT("Event_") + Tag); }, 0.35f, false);
}

void ARRGameMode::TakeShot(const FString& Tag)
{
	FString Extra;
	FParse::Value(FCommandLine::Get(), TEXT("RRShotTag="), Extra);
	const FString Name = FString::Printf(TEXT("RR_%02d_%s%s"), GMatchesPlayed + 1, *Tag, *Extra);
	FScreenshotRequest::RequestScreenshot(Name, true, false);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const FRotator CamRot = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation() : FRotator::ZeroRotator;
	const FVector PawnLoc = PC && PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : FVector::ZeroVector;
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Screenshot %s at t=%.1f cam=%s rot=%s pawn=%s"), *Name, Elapsed, *Cam.ToString(), *CamRot.ToString(), *PawnLoc.ToString());
	if (const ACharacter* Ch = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr)
	{
		const UCharacterMovementComponent* M = Ch->GetCharacterMovement();
		const float Feet = Ch->GetActorLocation().Z - Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(RRFeet), true, Ch);
		const FVector L = Ch->GetActorLocation();
		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, L, L - FVector(0, 0, 400), ECC_Visibility, Q);
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun]   feet z=%.1f ground(trace,complex)=%.1f floorDist=%.2f walkable=%d meshZ=%.1f"), Feet, bHit ? Hit.ImpactPoint.Z : -9999.0f,
			M ? M->CurrentFloor.FloorDist : -1.0f, M ? (int32)M->CurrentFloor.IsWalkableFloor() : -1, Ch->GetMesh()->GetComponentLocation().Z);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("RRDumpBig")))
	{
		for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
		{
			UPrimitiveComponent* C = *It;
			if (!C || C->GetWorld() != GetWorld() || !C->IsRegistered() || !C->IsVisible() || C->bHiddenInGame)
			{
				continue;
			}
			const FBoxSphereBounds B = C->Bounds;
			const bool bNear = FVector::Dist(B.Origin, Cam) < B.SphereRadius + 1500.0f;
			if (bNear && B.BoxExtent.GetMax() > 300.0f)
			{
				UE_LOG(LogRipeRun, Log, TEXT("[RipeRun]   big %s.%s (%s) origin=%s extent=%s"), C->GetOwner() ? *C->GetOwner()->GetName() : TEXT("-"), *C->GetName(), *C->GetClass()->GetName(), *B.Origin.ToString(), *B.BoxExtent.ToString());
			}
		}
	}
}

void ARRGameMode::HandleSeaFall(APawn* Pawn)
{
	++Falls;
	bRespawning = true;
	SeaPawn = Pawn;
	RespawnLeft = RR_Config()->RespawnDelay;
	const FVector Loc = Pawn->GetActorLocation();
	if (IRRPlayerInput* In = Cast<IRRPlayerInput>(Pawn))
	{
		In->RR_SetLocked(true);
	}
	if (IRRPlayerInput* Avatar = Cast<IRRPlayerInput>(Pawn))
	{
		Avatar->RR_EnterSea();
	}
	Timeline.Add(FString::Printf(TEXT("{\"t\":%.2f,\"fall\":%d,\"x\":%.0f}"), Elapsed, Falls, Loc.X));
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Sea fall %d at X=%.0f Y=%.0f (t=%.1f)"), Falls, Loc.X, Loc.Y, Elapsed);
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnSeaFall.Broadcast(Falls, Loc);
	}
}

void ARRGameMode::FinishRespawn()
{
	bRespawning = false;
	APawn* Pawn = SeaPawn.Get();
	if (!Pawn)
	{
		return;
	}
	if (Falls >= RR_Config()->MaxSeaFalls)
	{
		SetState(ERRMatchState::Defeat, ERRDefeatReason::LostAtSea);
		return;
	}
	const IRRCourse* C = Course();
	const FVector Spot = C ? C->RR_Checkpoint(Island) : FVector(200, 0, 300);
	if (IRRPlayerInput* Avatar = Cast<IRRPlayerInput>(Pawn))
	{
		Avatar->RR_RespawnAt(Spot);
	}
	if (IRRPlayerInput* In = Cast<IRRPlayerInput>(Pawn))
	{
		In->RR_SetLocked(false);
	}
	if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
	{
		if (URRAutoplayComponent* Bot = PC->FindComponentByClass<URRAutoplayComponent>())
		{
			Bot->NotifyRespawn(Island);
		}
	}
}

void ARRGameMode::WriteTelemetry()
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Telemetry");
	const FString Path = Dir / FString::Printf(TEXT("match_%d.json"), GMatchesPlayed);
	const FString Json = FString::Printf(TEXT("{\"result\":\"%s\",\"reason\":%d,\"elapsed\":%.2f,\"timeLeft\":%.2f,\"falls\":%d,\"eaten\":%d,\"ripeEats\":%d,\"island\":%d,\"autoplay\":%s,\"timeline\":[%s]}"),
		State == ERRMatchState::Victory ? TEXT("victory") : TEXT("defeat"), (int32)Reason, Elapsed, TimeLeft, Falls, FruitEaten, RipeEats, BestIsland + 1,
		bAutoplayActive ? TEXT("true") : TEXT("false"), *FString::Join(Timeline, TEXT(",")));
	FFileHelper::SaveStringToFile(Json, *Path);
}

void ARRGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StateTime += DeltaSeconds;
	// Glitch log: any real frame over 50 ms is a visible hitch.
	if (FApp::GetDeltaTime() > 0.05)
	{
		UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] HITCH %.0f ms at state time %.2f"), FApp::GetDeltaTime() * 1000.0, StateTime);
	}
	const URRMatchConfig* C = RR_Config();
	URREventSubsystem* E = URREventSubsystem::Get(this);
	while (NextShot < ShotTimes.Num() && (State != ERRMatchState::Ready ? Elapsed + C->CountdownSeconds : StateTime) >= ShotTimes[NextShot])
	{
		TakeShot(FString::Printf(TEXT("Shot_%03dds"), FMath::RoundToInt(ShotTimes[NextShot] * 10.0f)));
		++NextShot;
	}

	switch (State)
	{
	case ERRMatchState::Ready:
	{
		if (bWaitingForFlow)
		{
			// First tick (the pawn exists): hand the opening to the FactoryKit start screen and intro.
			if (!bFlowBegun)
			{
				bFlowBegun = true;
				if (UFactoryFlowSubsystem* Flow = UFactoryFlowSubsystem::Get(this))
				{
					Flow->OnStartGame.AddUniqueDynamic(this, &ARRGameMode::HandleFlowStart);
					Flow->Begin(bAutoplayActive);
				}
				else
				{
					HandleFlowStart();
				}
			}
			StateTime = 0.0f;
			// QA: -RRMenuShot=<s> captures the start screen itself (the shot clock above only starts after it).
			{
				static float MenuShotAt = -2.0f;
				if (MenuShotAt < -1.0f)
				{
					MenuShotAt = -1.0f;
					FParse::Value(FCommandLine::Get(), TEXT("RRMenuShot="), MenuShotAt);
				}
				if (MenuShotAt >= 0.0f && GetWorld()->GetRealTimeSeconds() >= MenuShotAt)
				{
					MenuShotAt = -1.0f;
					TakeShot(TEXT("Menu"));
				}
			}
			break;
		}
		const int32 Left = FMath::CeilToInt(C->CountdownSeconds - StateTime);
		if (Left != CountdownShown)
		{
			CountdownShown = Left;
			if (E)
			{
				E->OnCountdown.Broadcast(FMath::Max(Left, 0));
			}
		}
		if (StateTime >= C->CountdownSeconds)
		{
			SetState(ERRMatchState::Active);
			if (E)
			{
				E->OnIsland.Broadcast(0, RR_NumIslands());
			}
		}
		break;
	}
	case ERRMatchState::Active:
	{
		Elapsed += DeltaSeconds;
		HitGrace = FMath::Max(0.0f, HitGrace - DeltaSeconds);
		if (!bDigging)
		{
			TimeLeft = FMath::Max(0.0f, TimeLeft - DeltaSeconds);
		}
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (Pawn && !bRespawning)
		{
			const FVector L = Pawn->GetActorLocation();
			const float Feet = L.Z - 90.0f;
			if (Feet < C->SeaFallZ + RR_TideZ() && !bDigging)
			{
				HandleSeaFall(Pawn);
			}
			else if (const IRRCourse* Co = Course())
			{
				const int32 I = Co->RR_IslandAt(L);
				const ACharacter* Ch = Cast<ACharacter>(Pawn);
				const bool bGrounded = Ch && Ch->GetCharacterMovement() && Ch->GetCharacterMovement()->IsMovingOnGround();
				if (I != INDEX_NONE && I != Island && bGrounded)
				{
					Island = I;
					if (I > BestIsland)
					{
						BestIsland = I;
						Timeline.Add(FString::Printf(TEXT("{\"t\":%.2f,\"island\":%d}"), Elapsed, I));
						UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Reached island %d at t=%.1f"), I + 1, Elapsed);
						if (E)
						{
							E->OnIsland.Broadcast(I, Co->RR_NumIslands());
						}
					}
				}
			}
		}
		if (bRespawning)
		{
			RespawnLeft -= DeltaSeconds;
			if (RespawnLeft <= 0.0f)
			{
				FinishRespawn();
			}
		}
		if (bDigging)
		{
			DigLeft -= DeltaSeconds;
			if (DigLeft <= 0.0f)
			{
				bDigging = false;
				SetState(ERRMatchState::Victory);
				break;
			}
		}
		if (State == ERRMatchState::Active && TimeLeft <= 0.0f)
		{
			SetState(ERRMatchState::Defeat, ERRDefeatReason::TideCameIn);
		}
		break;
	}
	case ERRMatchState::Victory:
	case ERRMatchState::Defeat:
	{
		EndClock += DeltaSeconds;
		if (bEventShots && FMath::IsNearlyEqual(EndClock, 1.2f, DeltaSeconds * 0.51f))
		{
			TakeShot(State == ERRMatchState::Victory ? TEXT("Event_Victory") : TEXT("Event_Defeat"));
		}
		const float Delay = C->AutoplayRestartDelay;
		if (EndClock >= Delay && (bAutoplayActive || bExitAfter) && EndClock - DeltaSeconds < Delay)
		{
			int32 Runs = 1;
			FParse::Value(FCommandLine::Get(), TEXT("RRRuns="), Runs);
			if (bExitAfter && GMatchesPlayed >= FMath::Max(Runs, 1))
			{
				UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Exit after %d match(es)"), GMatchesPlayed);
				FPlatformMisc::RequestExit(false);
			}
			else
			{
				ReloadForRestart();
			}
		}
		break;
	}
	}
}

#undef LOCTEXT_NAMESPACE
