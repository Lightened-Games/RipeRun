// Copyright Ripe Run. All Rights Reserved.

#include "Components/RRGameFeelComponent.h"
#include "Components/RRPowerComponent.h"
#include "Feedback/RRFeedback.h"
#include "Framework/RREventSubsystem.h"
#include "Data/RRMatchConfig.h"
#include "Interfaces/RRInterfaces.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

URRGameFeelComponent::URRGameFeelComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void URRGameFeelComponent::BeginPlay()
{
	Super::BeginPlay();
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnMatchState.AddDynamic(this, &URRGameFeelComponent::HandleMatchState);
		E->OnCountdown.AddDynamic(this, &URRGameFeelComponent::HandleCountdown);
		E->OnJumped.AddDynamic(this, &URRGameFeelComponent::HandleJumped);
		E->OnLanded.AddDynamic(this, &URRGameFeelComponent::HandleLanded);
		E->OnCannonImpact.AddDynamic(this, &URRGameFeelComponent::HandleCannon);
		E->OnFootstep.AddDynamic(this, &URRGameFeelComponent::HandleFootstep);
		E->OnPicked.AddDynamic(this, &URRGameFeelComponent::HandlePicked);
		E->OnBandChanged.AddDynamic(this, &URRGameFeelComponent::HandleBand);
		E->OnSlotSelected.AddDynamic(this, &URRGameFeelComponent::HandleSelected);
		E->OnEaten.AddDynamic(this, &URRGameFeelComponent::HandleEaten);
		E->OnTossed.AddDynamic(this, &URRGameFeelComponent::HandleTossed);
		E->OnSplat.AddDynamic(this, &URRGameFeelComponent::HandleSplat);
		E->OnGullTelegraph.AddDynamic(this, &URRGameFeelComponent::HandleGullTelegraph);
		E->OnGullDive.AddDynamic(this, &URRGameFeelComponent::HandleGullDive);
		E->OnPlayerHit.AddDynamic(this, &URRGameFeelComponent::HandlePlayerHit);
		E->OnSeaFall.AddDynamic(this, &URRGameFeelComponent::HandleSeaFall);
		E->OnIceStrip.AddDynamic(this, &URRGameFeelComponent::HandleIce);
		E->OnFrozen.AddDynamic(this, &URRGameFeelComponent::HandleFrozen);
		E->OnBarricade.AddDynamic(this, &URRGameFeelComponent::HandleBarricade);
		E->OnDig.AddDynamic(this, &URRGameFeelComponent::HandleDig);
		E->OnTreasure.AddDynamic(this, &URRGameFeelComponent::HandleTreasure);
		E->OnTimeBonus.AddDynamic(this, &URRGameFeelComponent::HandleTimeBonus);
		E->OnIsland.AddDynamic(this, &URRGameFeelComponent::HandleIsland);
	}
	Ambience = RRFeedback::Loop2D(this, TEXT("Ambience"), AmbienceVolume);
}

void URRGameFeelComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	for (UAudioComponent* A : { Music.Get(), Ambience.Get(), GlideLoop.Get() })
	{
		if (A)
		{
			A->Stop();
		}
	}
	Super::EndPlay(Reason);
}

void URRGameFeelComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const IRRMatchInfo* Match = GetWorld() ? Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode()) : nullptr;
	if (Match && Music && Match->RR_State() == ERRMatchState::Active)
	{
		const URRMatchConfig* C = Match->RR_Config();
		const bool bWantRush = C && Match->RR_TimeLeft() <= C->MusicRushSeconds;
		if (bWantRush != bRush)
		{
			bRush = bWantRush;
			Music->SetPitchMultiplier(bRush ? C->MusicRushPitch : 1.0f);
		}
	}
	// Wind loop while gliding.
	const URRPowerComponent* Power = GetOwner() ? GetOwner()->FindComponentByClass<URRPowerComponent>() : nullptr;
	const bool bGlide = Power && (Power->IsGliding() || Power->IsDrifting());
	if (bGlide && !GlideLoop)
	{
		GlideLoop = RRFeedback::Loop2D(this, TEXT("Glide"), 0.55f);
	}
	else if (!bGlide && GlideLoop)
	{
		GlideLoop->FadeOut(0.25f, 0.0f);
		GlideLoop = nullptr;
	}
}

void URRGameFeelComponent::Shake(bool bImpact, float Scale)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC)
	{
		PC = UGameplayStatics::GetPlayerController(this, 0);
	}
	if (PC)
	{
		if (bImpact)
		{
			PC->ClientStartCameraShake(URRImpactShake::StaticClass(), Scale);
		}
		else
		{
			PC->ClientStartCameraShake(URRMicroShake::StaticClass(), Scale);
		}
	}
}

void URRGameFeelComponent::HitStop()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	Owner->CustomTimeDilation = HitStopDilation;
	TWeakObjectPtr<AActor> Weak(Owner);
	GetWorld()->GetTimerManager().SetTimer(HitStopTimer, [Weak]()
	{
		if (Weak.IsValid())
		{
			Weak->CustomTimeDilation = 1.0f;
		}
	}, HitStopSeconds, false);
}

void URRGameFeelComponent::HandleMatchState(ERRMatchState State, ERRDefeatReason Reason)
{
	if (State == ERRMatchState::Active)
	{
		RRFeedback::Sound2D(this, TEXT("Go"), 0.9f);
		if (!Music)
		{
			Music = RRFeedback::Loop2D(this, TEXT("Music"), MusicVolume);
		}
	}
	else if (State == ERRMatchState::Victory)
	{
		if (Music) { Music->FadeOut(0.6f, 0.0f); Music = nullptr; }
		RRFeedback::Sound2D(this, TEXT("Fanfare"), 1.0f);
	}
	else if (State == ERRMatchState::Defeat)
	{
		if (Music) { Music->FadeOut(0.4f, 0.0f); Music = nullptr; }
		RRFeedback::Sound2D(this, TEXT("Defeat"), 0.9f);
	}
}

void URRGameFeelComponent::HandleCountdown(int32 SecondsLeft)
{
	if (SecondsLeft > 0)
	{
		RRFeedback::Sound2D(this, TEXT("Tick"), 0.8f);
	}
}

void URRGameFeelComponent::HandleJumped(FVector Location, float Strength)
{
	RRFeedback::Vfx(this, TEXT("Dust"), Location, FRotator::ZeroRotator, 0.8f + 0.4f * Strength);
	RRFeedback::Sound(this, Strength > 1.5f ? TEXT("Boing") : TEXT("Jump"), Location, 0.7f, FMath::FRandRange(0.95f, 1.05f));
}

void URRGameFeelComponent::HandleLanded(FVector Location, float Speed)
{
	const float Alpha = FMath::Clamp((Speed - MinLandingShakeSpeed) / FMath::Max(HardLandingSpeed - MinLandingShakeSpeed, 1.0f), 0.0f, 1.0f);
	RRFeedback::Vfx(this, TEXT("Dust"), Location, FRotator::ZeroRotator, 0.8f + Alpha * 1.2f);
	RRFeedback::Sound(this, TEXT("Land"), Location, 0.45f + 0.5f * Alpha, FMath::FRandRange(0.95f, 1.05f));
	if (Speed > MinLandingShakeSpeed)
	{
		Shake(false, 0.6f + Alpha * 1.6f);
	}
	if (Alpha >= HitStopLandingAlpha)
	{
		HitStop();
	}
}

void URRGameFeelComponent::HandleCannon(FVector Location, float Radius)
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	const float D = FVector::Dist2D(Owner->GetActorLocation(), Location);
	const float Alpha = 1.0f - FMath::Clamp((D - Radius) / FMath::Max(CannonShakeRange, 1.0f), 0.0f, 1.0f);
	if (Alpha > 0.05f)
	{
		Shake(true, 0.4f + 1.4f * Alpha);
	}
	if (D <= Radius)
	{
		HitStop();
	}
}

void URRGameFeelComponent::HandleFootstep(FVector Location, float Strength)
{
	RRFeedback::Sound(this, Strength > 0.5f ? TEXT("StepIce") : TEXT("Step"), Location, FootstepVolume, FMath::FRandRange(0.9f, 1.1f));
	RRFeedback::Vfx(this, TEXT("Dust"), Location, FRotator::ZeroRotator, 0.35f);
}

void URRGameFeelComponent::HandlePicked(ERRFruitType Type, float Ripeness, int32 Slot, FVector Location)
{
	RRFeedback::Sound(this, TEXT("Pick"), Location, 0.9f, FMath::FRandRange(0.95f, 1.08f));
	RRFeedback::Vfx(this, TEXT("Leaves"), Location, FRotator::ZeroRotator, 1.0f);
	Shake(false, 0.35f);
}

void URRGameFeelComponent::HandleBand(int32 Slot, ERRFruitType Type, ERRRipeBand Band)
{
	if (Band == ERRRipeBand::Ripe)
	{
		RRFeedback::Sound2D(this, TEXT("Ripe"), 0.55f);
	}
	else if (Band == ERRRipeBand::Overripe)
	{
		RRFeedback::Sound2D(this, TEXT("Rot"), 0.6f);
	}
}

void URRGameFeelComponent::HandleSelected(int32 Slot)
{
	RRFeedback::Sound2D(this, TEXT("Click"), 0.45f, 0.9f + 0.06f * Slot);
}

void URRGameFeelComponent::HandleEaten(ERRFruitType Type, ERRRipeBand Band, FVector Location, float Duration)
{
	const FName Bite = Band == ERRRipeBand::Green ? TEXT("Crunch") : (Band == ERRRipeBand::Ripe ? TEXT("Bite") : TEXT("Squelch"));
	RRFeedback::Sound(this, Bite, Location, 0.9f);
	FName Power = NAME_None;
	switch (Type)
	{
	case ERRFruitType::Spring: Power = TEXT("PowerSpring"); break;
	case ERRFruitType::Wing: Power = TEXT("PowerWing"); break;
	case ERRFruitType::Frost: Power = TEXT("PowerFrost"); break;
	case ERRFruitType::Iron: Power = TEXT("PowerIron"); break;
	case ERRFruitType::Golden: Power = TEXT("Chime"); break;
	default: break;
	}
	if (Power != NAME_None)
	{
		RRFeedback::Sound(this, Power, Location, 0.85f, Band == ERRRipeBand::Overripe ? 0.78f : (Band == ERRRipeBand::Green ? 1.12f : 1.0f));
	}
	if (Band == ERRRipeBand::Overripe)
	{
		RRFeedback::Sound2D(this, TEXT("Backfire"), 0.8f);
		Shake(true, 0.5f);
	}
	else
	{
		Shake(false, 0.6f);
	}
	const FName Fx = Type == ERRFruitType::Frost ? TEXT("Frost") : (Type == ERRFruitType::Golden ? TEXT("Sparkle") : TEXT("Juice"));
	RRFeedback::Vfx(this, Fx, Location + FVector(0, 0, 60), FRotator::ZeroRotator, 1.0f);
}

void URRGameFeelComponent::HandleTossed(FVector Location, float Strength)
{
	RRFeedback::Sound(this, TEXT("Toss"), Location, 0.7f);
}

void URRGameFeelComponent::HandleSplat(ERRFruitType Type, FVector Location, AActor* Splat)
{
	RRFeedback::Sound(this, TEXT("Splat"), Location, 1.0f);
	RRFeedback::Vfx(this, TEXT("Juice"), Location + FVector(0, 0, 10), FRotator::ZeroRotator, 1.4f);
}

void URRGameFeelComponent::HandleGullTelegraph(FVector Location, float Strength)
{
	RRFeedback::Sound(this, TEXT("Gull"), Location + FVector(0, 0, 400), 1.0f, FMath::FRandRange(0.92f, 1.1f));
}

void URRGameFeelComponent::HandleGullDive(FVector Location, float Strength)
{
	RRFeedback::Sound(this, TEXT("Dive"), Location, 0.8f);
	RRFeedback::Vfx(this, TEXT("Dust"), Location, FRotator::ZeroRotator, 0.8f);
}

void URRGameFeelComponent::HandlePlayerHit(FVector Location, float Strength)
{
	RRFeedback::Sound(this, TEXT("Hit"), Location, 1.0f);
	RRFeedback::Vfx(this, TEXT("Feathers"), Location + FVector(0, 0, 80), FRotator::ZeroRotator, 1.0f);
	Shake(true, 1.0f);
	HitStop();
}

void URRGameFeelComponent::HandleSeaFall(int32 Falls, FVector Location)
{
	RRFeedback::Sound(this, TEXT("Splash"), Location, 1.0f);
	RRFeedback::Vfx(this, TEXT("Splash"), FVector(Location.X, Location.Y, 0.0f), FRotator::ZeroRotator, 1.6f);
	Shake(true, 1.2f);
	HitStop();
}

void URRGameFeelComponent::HandleIce(FVector Location, float Length)
{
	RRFeedback::Sound(this, TEXT("Ice"), Location, 1.0f);
}

void URRGameFeelComponent::HandleFrozen(FVector Location, float Seconds)
{
	RRFeedback::Sound(this, TEXT("Ice"), Location, 1.0f, 0.8f);
	RRFeedback::Vfx(this, TEXT("Frost"), Location, FRotator::ZeroRotator, 1.6f);
	Shake(true, 0.6f);
	HitStop();
}

void URRGameFeelComponent::HandleBarricade(FVector Location, bool bBroken)
{
	RRFeedback::Sound(this, bBroken ? TEXT("Smash") : TEXT("Clank"), Location, 1.0f);
	RRFeedback::Vfx(this, TEXT("Splinters"), Location, FRotator::ZeroRotator, bBroken ? 1.6f : 0.8f);
	Shake(true, bBroken ? 1.2f : 0.6f);
	HitStop();
}

void URRGameFeelComponent::HandleDig(FVector Location, float Seconds)
{
	RRFeedback::Sound(this, TEXT("Dig"), Location, 1.0f);
	RRFeedback::Vfx(this, TEXT("Dust"), Location, FRotator::ZeroRotator, 1.4f);
}

void URRGameFeelComponent::HandleTreasure(FVector Location, float Strength)
{
	RRFeedback::Vfx(this, TEXT("Sparkle"), Location + FVector(0, 0, 60), FRotator::ZeroRotator, 2.0f);
	RRFeedback::Sound(this, TEXT("Chime"), Location, 1.0f);
	Shake(false, 1.0f);
}

void URRGameFeelComponent::HandleTimeBonus(float Seconds, FVector Location)
{
	RRFeedback::Sound2D(this, TEXT("Chime"), 0.8f, 1.2f);
}

void URRGameFeelComponent::HandleIsland(int32 Island, int32 Total)
{
	if (Island > 0)
	{
		RRFeedback::Sound2D(this, TEXT("Island"), 0.55f);
	}
}
