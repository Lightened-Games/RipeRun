// Copyright Ripe Run. All Rights Reserved.

#include "Framework/RRAutoplayComponent.h"
#include "Components/RRBasketComponent.h"
#include "Data/RRMatchConfig.h"
#include "Interfaces/RRInterfaces.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RipeRun.h"
#include "EngineUtils.h"
#include "FactoryKit/FactoryFlowSubsystem.h"

URRAutoplayComponent::URRAutoplayComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	bAutoActivate = false;
}

void URRAutoplayComponent::Activate(bool bReset)
{
	Super::Activate(bReset);
	FParse::Value(FCommandLine::Get(), TEXT("RRSkill="), Skill);
	FParse::Value(FCommandLine::Get(), TEXT("RRTakeHits="), ShowcaseTakeHits);
	Skill = FMath::Clamp(Skill, 0.0f, 1.0f);
	FString Defeat;
	if (FParse::Value(FCommandLine::Get(), TEXT("RRDefeat="), Defeat))
	{
		bDefeatTide = Defeat.Equals(TEXT("Tide"), ESearchCase::IgnoreCase);
		bDefeatSea = !bDefeatTide;
	}
	else
	{
		bDefeatSea = FParse::Param(FCommandLine::Get(), TEXT("RRDefeat"));
	}
	LoadRoute();
	bBotActive = true;
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Bot active: %d steps, skill %.2f, defeat sea=%d tide=%d"), Steps.Num(), Skill, bDefeatSea ? 1 : 0, bDefeatTide ? 1 : 0);
}

void URRAutoplayComponent::LoadRoute()
{
	Steps.Reset();
	const URRMatchConfig* C = URRMatchConfig::Get(this);
	// The fork: steps noted "[N]" belong to the north line (barrels + bridge), "[S]" to the south line (frost + crab key).
	// -RRBranch=N|S picks one; otherwise the bot alternates per round so a recording session shows both.
	static int32 GRounds = 0;
	FString Branch;
	if (!FParse::Value(FCommandLine::Get(), TEXT("RRBranch="), Branch))
	{
		Branch = (GRounds % 2 == 0) ? TEXT("N") : TEXT("S");
	}
	++GRounds;
	const FString Skip = Branch.Equals(TEXT("N"), ESearchCase::IgnoreCase) ? TEXT("[S]") : TEXT("[N]");
	if (C && C->BotRoute)
	{
		TArray<FName> Names = C->BotRoute->GetRowNames();
		Names.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
		for (const FName& N : Names)
		{
			if (const FRRBotStepRow* R = C->BotRoute->FindRow<FRRBotStepRow>(N, TEXT("Bot")))
			{
				if (!R->Note.StartsWith(Skip))
				{
					Steps.Add(*R);
				}
			}
		}
	}
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Bot takes the %s branch"), *Branch);
	Index = 0;
	StepTime = 0.0f;
	bActionDone = false;
}

APawn* URRAutoplayComponent::Pawn() const
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	return PC ? PC->GetPawn() : nullptr;
}

IRRPlayerInput* URRAutoplayComponent::Avatar() const
{
	return Cast<IRRPlayerInput>(Pawn());
}

URRBasketComponent* URRAutoplayComponent::Basket() const
{
	const APawn* P = Pawn();
	return P ? P->FindComponentByClass<URRBasketComponent>() : nullptr;
}

void URRAutoplayComponent::Steer(const FVector& Target, float Scale)
{
	IRRPlayerInput* A = Avatar();
	const APawn* P = Pawn();
	if (!A || !P)
	{
		return;
	}
	const FVector To = (Target - P->GetActorLocation()) * FVector(1, 1, 0);
	const FVector Dir = To.GetSafeNormal();
	// The camera yaw is fixed at 0: axis Y = world +X, axis X = world +Y.
	A->RR_Move(FVector2D(Dir.Y, Dir.X) * Scale);
}

bool URRAutoplayComponent::Dodge(const FVector& Loc, const FVector& Goal)
{
	TArray<FVector4> Dangers;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (const IRRDangerSource* Src = Cast<IRRDangerSource>(*It))
		{
			Src->RR_GetDangers(Dangers);
		}
	}
	for (const FVector4& D : Dangers)
	{
		const FVector To = FVector(Loc.X - D.X, Loc.Y - D.Y, 0.0f);
		if (To.Size() >= D.W + DodgeMargin + (bDodging ? DodgeExitExtra : 0.0f))
		{
			continue;
		}
		// Showcase mistakes: the first few rings are "misread" and the bot keeps going, so the film shows a hit and the recovery.
		const FVector2D Key(D.X, D.Y);
		if (MisreadRings.Contains(Key))
		{
			continue;
		}
		const IRRMatchInfo* MI = Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode());
		if (MisreadRings.Num() < ShowcaseTakeHits && MI && MI->RR_Island() >= ShowcaseHitFromIsland)
		{
			MisreadRings.Add(Key);
			UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Bot misreads a cannon ring (%d/%d)"), MisreadRings.Num(), ShowcaseTakeHits);
			continue;
		}
		const FVector Away = To.IsNearlyZero() ? FVector(0.0f, 1.0f, 0.0f) : To.GetSafeNormal();
		const FVector ToGoal = FVector(Goal.X - Loc.X, Goal.Y - Loc.Y, 0.0f).GetSafeNormal();
		const FVector Dir = (Away + DodgeGoalBias * ToGoal).GetSafeNormal();
		Steer(Loc + (Dir.IsNearlyZero() ? Away : Dir) * 600.0f);
		if (!bDodging)
		{
			++Dodges;
			UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Bot dodges a cannon ring (%d)"), Dodges);
		}
		bDodging = true;
		return true;
	}
	return false;
}

bool URRAutoplayComponent::FindOtherSpot(const FVector& Loc, FVector& OutStand) const
{
	const IRRPickable* Best = nullptr;
	const AActor* BestActor = nullptr;
	float BestD = 600.0f;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (const IRRPickable* T = Cast<IRRPickable>(*It))
		{
			const float D = FVector::Dist2D(It->GetActorLocation(), Loc);
			if (D < BestD)
			{
				BestD = D;
				Best = T;
				BestActor = *It;
			}
		}
	}
	if (!Best)
	{
		return false;
	}
	int32 Pick = INDEX_NONE;
	float Score = TNumericLimits<float>::Max();
	for (int32 I = 0; I < Best->RR_NumSpots(); ++I)
	{
		int32 Found = INDEX_NONE;
		FVector At;
		if (Best->RR_FindFruit(Best->RR_SpotLocation(I), 40.0f, Found, At) && Found == I)
		{
			const float R = Best->RR_SpotRipeness(I);
			const float S = FMath::Abs(R - 0.6f) + (R >= 0.8f ? 1.0f : 0.0f);
			if (S < Score)
			{
				Score = S;
				Pick = I;
			}
		}
	}
	if (Pick == INDEX_NONE)
	{
		return false;
	}
	const FVector Trunk = BestActor->GetActorLocation();
	OutStand = Trunk + (Best->RR_SpotLocation(Pick) - Trunk).GetSafeNormal2D() * 175.0f;
	return true;
}

void URRAutoplayComponent::Advance()
{
	bRetrying = false;
	++Index;
	StepTime = 0.0f;
	bActionDone = false;
	bLeftGround = false;
	Delay = (1.0f - Skill) * MaxReactionDelay * FMath::FRand();
	Noise = FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), 0.0f) * (1.0f - Skill) * MaxAimNoise;
	if (Steps.IsValidIndex(Index))
	{
		UE_LOG(LogRipeRun, Verbose, TEXT("[RipeRun] Bot step %d: %s"), Index, *Steps[Index].Note);
	}
}

void URRAutoplayComponent::NotifyRespawn(int32 Island)
{
	// Resume from the last checkpoint step for that island.
	int32 Resume = INDEX_NONE;
	for (int32 I = 0; I < Steps.Num(); ++I)
	{
		if (Steps[I].Action == ERRBotAction::Checkpoint && Steps[I].Island == Island)
		{
			Resume = I;
		}
	}
	if (Resume != INDEX_NONE && !bDefeatSea)
	{
		Index = Resume;
		StepTime = 0.0f;
		bActionDone = false;
	}
	UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Bot respawned on island %d, resuming at step %d"), Island + 1, Index);
}

void URRAutoplayComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	IRRPlayerInput* A = Avatar();
	const APawn* P = Pawn();
	const IRRMatchInfo* Match = GetWorld() ? Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode()) : nullptr;
	if (!bBotActive || !A || !P || !Match || Match->RR_State() != ERRMatchState::Active || A->RR_IsLocked())
	{
		return;
	}
	// FactoryKit take-over: while a human drives, the bot stands down.
	if (const UFactoryFlowSubsystem* Flow = UFactoryFlowSubsystem::Get(this))
	{
		if (Flow->IsAutoplay() && !Flow->IsBotDriving())
		{
			return;
		}
	}
	if (JumpRelease >= 0.0f)
	{
		JumpRelease -= DeltaTime;
		if (JumpRelease < 0.0f)
		{
			A->RR_JumpReleased();
		}
	}
	if (bDefeatTide)
	{
		A->RR_Move(FVector2D::ZeroVector);
		return;
	}
	if (bDefeatSea)
	{
		// Walk off the start island's side into the sea, three times.
		Steer(P->GetActorLocation() + FVector(0.0f, 1000.0f, 0.0f));
		return;
	}
	if (!Steps.IsValidIndex(Index))
	{
		A->RR_Move(FVector2D::ZeroVector);
		return;
	}
	StepTime += DeltaTime;
	if (Delay > 0.0f)
	{
		Delay -= DeltaTime;
		A->RR_Move(FVector2D::ZeroVector);
		return;
	}
	const FRRBotStepRow& S = Steps[Index];
	const ACharacter* Ch = Cast<ACharacter>(P);
	const UCharacterMovementComponent* Move = Ch ? Ch->GetCharacterMovement() : nullptr;
	const bool bGround = Move && Move->IsMovingOnGround();
	URRBasketComponent* B = Basket();
	const FVector Loc = P->GetActorLocation();

	// Cannon rings: step out first, then pick the route back up (a pick or eat that had not happened yet re-approaches).
	if (bGround && S.Action != ERRBotAction::Jump && !S.bRunThrough)
	{
		const bool bHasGoal = S.Action == ERRBotAction::MoveTo || S.Action == ERRBotAction::Dig;
		if (Dodge(Loc, bHasGoal ? S.Target : Loc))
		{
			return;
		}
		if (bDodging)
		{
			bDodging = false;
			const bool bStationary = S.Action == ERRBotAction::Pick || S.Action == ERRBotAction::Eat || S.Action == ERRBotAction::Toss || S.Action == ERRBotAction::WaitBand
				|| (S.Action == ERRBotAction::Wait && !S.Target.IsNearlyZero());
			if (bStationary && !bActionDone && Steps.IsValidIndex(Index - 1) && Steps[Index - 1].Action == ERRBotAction::MoveTo)
			{
				--Index;
				StepTime = 0.0f;
				return;
			}
			StepTime = 0.0f;
		}
	}

	// Hop over things on the ground ahead (rolling barrels, crabs, armed traps), like a player would.
	// The first ShowcaseTrapHits traps are walked into (the film shows the snap and the cost).
	HopClock -= DeltaTime;
	// Never hop while a power runs: with Spring active a "small" hop becomes a full leap (it threw the pirate past the dune).
	const IRRPowerHolder* PH = Cast<IRRPowerHolder>(P);
	const bool bPowered = PH && PH->RR_ActivePower() != ERRFruitType::None;
	if (bGround && !bPowered && HopClock <= 0.0f && S.Action != ERRBotAction::Jump && S.Action != ERRBotAction::Stomp)
	{
		TArray<FVector4> Hazards;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (const IRRJumpHazard* H = Cast<IRRJumpHazard>(*It))
			{
				const int32 Before = Hazards.Num();
				H->RR_GetJumpHazards(Hazards);
				if (It->Tags.Contains(TEXT("RR.Trap")) && Hazards.Num() > Before)
				{
					const FVector2D Key(Hazards.Last().X, Hazards.Last().Y);
					if (TrapsTaken.Contains(Key) || (TrapsTaken.Num() < ShowcaseTrapHits && FVector::Dist2D(Loc, FVector(Hazards.Last())) < 300.0f))
					{
						TrapsTaken.AddUnique(Key);
						Hazards.SetNum(Before);
					}
				}
			}
		}
		const FVector Vel = P->GetVelocity() * FVector(1, 1, 0);
		for (const FVector4& H : Hazards)
		{
			const FVector To = FVector(H.X - Loc.X, H.Y - Loc.Y, 0.0f);
			const float Ahead = FVector::DotProduct(To, Vel.GetSafeNormal());
			if (Vel.Size() > 120.0f && Ahead > 0.0f && To.Size() < H.W + HopDistance && FMath::Abs(H.Z - (Loc.Z - 90.0f)) < 150.0f)
			{
				A->RR_JumpPressed();
				JumpRelease = JumpHoldSeconds;
				HopClock = 0.7f;
				UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Bot hops a hazard"));
				break;
			}
		}
	}

	if (bRetrying)
	{
		// Walking to another spot of the same tree before picking again.
		if (FVector::Dist2D(Loc, RetryGoal) > 30.0f && StepTime < 5.0f)
		{
			Steer(RetryGoal, FMath::Clamp(FVector::Dist2D(Loc, RetryGoal) / 160.0f, 0.35f, 1.0f));
			return;
		}
		A->RR_Move(FVector2D::ZeroVector);
		bRetrying = false;
		StepTime = 0.0f;
		bActionDone = false;
	}

	switch (S.Action)
	{
	case ERRBotAction::Stomp:
	{
		// Run at the nearest live crab and jump onto it.
		AActor* Crab = nullptr;
		float Best = 1800.0f;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			TArray<FVector4> H;
			if (It->Tags.Contains(TEXT("RR.Crab")))
			{
				if (const IRRJumpHazard* J = Cast<IRRJumpHazard>(*It))
				{
					J->RR_GetJumpHazards(H);
				}
				const float D = FVector::Dist2D(It->GetActorLocation(), Loc);
				if (H.Num() > 0 && D < Best)
				{
					Best = D;
					Crab = *It;
				}
			}
		}
		if (!Crab || StepTime > 7.0f)
		{
			Advance();
			break;
		}
		const FVector CL = Crab->GetActorLocation() + Crab->GetVelocity() * 0.35f;
		Steer(CL);
		if (bGround && !bActionDone && FVector::Dist2D(CL, Loc) < StompJumpDistance)
		{
			A->RR_JumpPressed();
			JumpRelease = JumpHoldSeconds;
			bActionDone = true;
		}
		if (!bGround)
		{
			bLeftGround = true;
		}
		if (bActionDone && bLeftGround && bGround)
		{
			// Landed: crab flipped or missed; try once more if missed.
			bActionDone = false;
			bLeftGround = false;
		}
		break;
	}
	case ERRBotAction::MoveTo:
	case ERRBotAction::Dig:
	{
		const FVector Goal = S.Target + Noise;
		const float D = FVector::Dist2D(Loc, Goal);
		const bool bEaseIn = S.Action == ERRBotAction::MoveTo && !S.bRunThrough;
		Steer(Goal, bEaseIn ? FMath::Clamp(D / FMath::Max(ArriveSlowRadius, 1.0f), ArriveMinInput, 1.0f) : 1.0f);
		// Stuck recovery: intent to move but not moving on the ground -> hop.
		StuckClock += DeltaTime;
		if (StuckClock >= StuckSeconds)
		{
			if (bGround && FVector::Dist2D(Loc, StuckFrom) < StuckDistance)
			{
				A->RR_JumpPressed();
				JumpRelease = JumpHoldSeconds;
			}
			StuckFrom = Loc;
			StuckClock = 0.0f;
		}
		if (S.Action == ERRBotAction::MoveTo && (D <= S.Param || StepTime > StepTimeout))
		{
			if (!S.bRunThrough)
			{
				A->RR_Move(FVector2D::ZeroVector);
			}
			Advance();
		}
		break;
	}
	case ERRBotAction::Jump:
	{
		if (!bGround)
		{
			bLeftGround = true;
		}
		// Re-press until airborne (a swallowed press on a just-landed barrel walked the pirate off the edge).
		// In the air, ease off near the target so a short hop lands on the barrel instead of a metre past it.
		const float ToTarget = FVector::Dist2D(Loc, S.Target);
		Steer(S.Target, bLeftGround ? FMath::Clamp(ToTarget / 160.0f, 0.1f, 1.0f) : 1.0f);
		if (!bActionDone || (!bLeftGround && bGround && StepTime - LastJumpPress > 0.15f && StepTime < 1.2f))
		{
			A->RR_JumpPressed();
			JumpRelease = JumpHoldSeconds;
			bActionDone = true;
			LastJumpPress = StepTime;
		}
		if ((bLeftGround && bGround && StepTime > 0.3f) || StepTime > FMath::Max(S.Param, 1.0f) + 4.0f)
		{
			UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Bot landed at %.0f,%.0f,%.0f aiming %.0f,%.0f (%s)"), Loc.X, Loc.Y, Loc.Z, S.Target.X, S.Target.Y, *S.Note);
			Advance();
		}
		break;
	}
	case ERRBotAction::Pick:
	case ERRBotAction::Select:
	case ERRBotAction::Eat:
	case ERRBotAction::Toss:
	{
		if ((S.Action == ERRBotAction::Toss || S.Action == ERRBotAction::Eat) && !S.Target.IsNearlyZero() && StepTime < 0.3f)
		{
			// Turn to face the toss / power direction first (a frost strip freezes along the facing).
			Steer(S.Target, FaceInputScale);
			break;
		}
		A->RR_Move(FVector2D::ZeroVector);
		auto Filled = [B]() { int32 N = 0; for (int32 I = 0; B && I < B->Num(); ++I) { N += B->IsEmptySlot(I) ? 0 : 1; } return N; };
		if (S.Action == ERRBotAction::Eat && S.Slot == SkipEatSlot)
		{
			// After a respawn the tree spot was already stripped: never eat whatever else sits in that slot.
			UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Bot skips eating slot %d (nothing was picked)"), S.Slot + 1);
			SkipEatSlot = INDEX_NONE;
			Advance();
			break;
		}
		if (!bActionDone)
		{
			PickFilledBefore = Filled();
			A->RR_SelectSlot(S.Slot);
			if (S.Action == ERRBotAction::Pick) { A->RR_Pick(); }
			else if (S.Action == ERRBotAction::Eat) { A->RR_Eat(); }
			else if (S.Action == ERRBotAction::Toss) { A->RR_Toss(); }
			bActionDone = true;
		}
		if (StepTime >= ActionPause + ((S.Action == ERRBotAction::Toss || !S.Target.IsNearlyZero()) ? 0.3f : 0.0f))
		{
			if (S.Action == ERRBotAction::Pick)
			{
				const bool bGot = Filled() > PickFilledBefore;
				SkipEatSlot = bGot ? INDEX_NONE : S.Slot;
				// The usual spot was stripped (a respawn): walk round the tree to another hanging fruit, ripest-but-not-rotten first.
				if (!bGot && PickRetries < 2 && FindOtherSpot(Loc, RetryGoal))
				{
					++PickRetries;
					bRetrying = true;
					StepTime = 0.0f;
					bActionDone = false;
					UE_LOG(LogRipeRun, Log, TEXT("[RipeRun] Bot walks round the tree to another fruit"));
					break;
				}
				PickRetries = 0;
			}
			Advance();
		}
		break;
	}
	case ERRBotAction::WaitBand:
	{
		A->RR_Move(FVector2D::ZeroVector);
		const bool bReady = B && !B->IsEmptySlot(S.Slot) && (uint8)B->BandOf(S.Slot) >= (uint8)S.Band;
		if (bReady || StepTime > WaitBandTimeout || (B && B->IsEmptySlot(S.Slot)))
		{
			if (!bReady)
			{
				UE_LOG(LogRipeRun, Warning, TEXT("[RipeRun] Bot WaitBand slot %d gave up after %.1fs"), S.Slot + 1, StepTime);
			}
			Advance();
		}
		break;
	}
	case ERRBotAction::Wait:
		if (!S.Target.IsNearlyZero())
		{
			// Ride a launch (blowhole): stand still until thrown up, steer to the target in the air, done on landing.
			if (!bGround)
			{
				bLeftGround = true;
				Steer(S.Target);
			}
			else
			{
				A->RR_Move(FVector2D::ZeroVector);
				if (bLeftGround && StepTime > 0.4f)
				{
					Advance();
					break;
				}
			}
			if (StepTime >= S.Param)
			{
				Advance();
			}
			break;
		}
		A->RR_Move(FVector2D::ZeroVector);
		if (StepTime >= S.Param)
		{
			Advance();
		}
		break;
	case ERRBotAction::Checkpoint:
		Advance();
		break;
	}
}
