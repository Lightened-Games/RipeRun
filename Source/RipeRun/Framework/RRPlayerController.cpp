// Copyright Ripe Run. All Rights Reserved.

#include "Framework/RRPlayerController.h"
#include "Framework/RRAutoplayComponent.h"
#include "Interfaces/RRInterfaces.h"
#include "UI/RRHUDWidget.h"
#include "Data/RRHUDStyle.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "FactoryKit/FactoryFlowSubsystem.h"

ARRPlayerController::ARRPlayerController()
{
	HUDClass = URRHUDWidget::StaticClass();
	HUDStyle = TSoftObjectPtr<URRHUDStyle>(FSoftObjectPath(TEXT("/Game/RipeRun/Data/DA_RR_HUDStyle.DA_RR_HUDStyle")));
	bShowMouseCursor = false;
}

void ARRPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
	CreateHUD();
}

void ARRPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* A = NewObject<UInputAction>(this, Name);
		A->ValueType = Type;
		return A;
	};
	MoveAction = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	JumpAction = MakeAction(TEXT("IA_Jump"), EInputActionValueType::Boolean);
	PickAction = MakeAction(TEXT("IA_Pick"), EInputActionValueType::Boolean);
	EatAction = MakeAction(TEXT("IA_Eat"), EInputActionValueType::Boolean);
	TossAction = MakeAction(TEXT("IA_Toss"), EInputActionValueType::Boolean);
	WheelAction = MakeAction(TEXT("IA_SlotWheel"), EInputActionValueType::Axis1D);
	RestartAction = MakeAction(TEXT("IA_Restart"), EInputActionValueType::Boolean);
	for (int32 I = 0; I < 4; ++I)
	{
		SlotActions.Add(MakeAction(*FString::Printf(TEXT("IA_Slot%d"), I + 1), EInputActionValueType::Boolean));
	}

	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_RipeRun"));
	auto MapMove = [this](const FKey& Key, bool bSwizzle, bool bNegate)
	{
		FEnhancedActionKeyMapping& M = Mapping->MapKey(MoveAction, Key);
		if (bSwizzle)
		{
			M.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
		}
		if (bNegate)
		{
			M.Modifiers.Add(NewObject<UInputModifierNegate>(this));
		}
	};
	MapMove(EKeys::W, true, false);
	MapMove(EKeys::S, true, true);
	MapMove(EKeys::D, false, false);
	MapMove(EKeys::A, false, true);
	MapMove(EKeys::Up, true, false);
	MapMove(EKeys::Down, true, true);
	MapMove(EKeys::Right, false, false);
	MapMove(EKeys::Left, false, true);
	Mapping->MapKey(LookAction, EKeys::Mouse2D);
	Mapping->MapKey(JumpAction, EKeys::SpaceBar);
	Mapping->MapKey(PickAction, EKeys::E);
	Mapping->MapKey(EatAction, EKeys::F);
	Mapping->MapKey(TossAction, EKeys::Q);
	Mapping->MapKey(WheelAction, EKeys::MouseWheelAxis);
	Mapping->MapKey(RestartAction, EKeys::R);
	const FKey SlotKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	for (int32 I = 0; I < 4; ++I)
	{
		Mapping->MapKey(SlotActions[I], SlotKeys[I]);
	}

	if (UEnhancedInputComponent* EI = Cast<UEnhancedInputComponent>(InputComponent))
	{
		EI->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ARRPlayerController::OnMove);
		EI->BindAction(MoveAction, ETriggerEvent::Completed, this, &ARRPlayerController::OnMoveStop);
		EI->BindAction(LookAction, ETriggerEvent::Triggered, this, &ARRPlayerController::OnLook);
		EI->BindAction(JumpAction, ETriggerEvent::Started, this, &ARRPlayerController::OnJump);
		EI->BindAction(JumpAction, ETriggerEvent::Completed, this, &ARRPlayerController::OnJumpStop);
		EI->BindAction(PickAction, ETriggerEvent::Started, this, &ARRPlayerController::OnPick);
		EI->BindAction(EatAction, ETriggerEvent::Started, this, &ARRPlayerController::OnEat);
		EI->BindAction(TossAction, ETriggerEvent::Started, this, &ARRPlayerController::OnToss);
		EI->BindAction(SlotActions[0], ETriggerEvent::Started, this, &ARRPlayerController::OnSlot1);
		EI->BindAction(SlotActions[1], ETriggerEvent::Started, this, &ARRPlayerController::OnSlot2);
		EI->BindAction(SlotActions[2], ETriggerEvent::Started, this, &ARRPlayerController::OnSlot3);
		EI->BindAction(SlotActions[3], ETriggerEvent::Started, this, &ARRPlayerController::OnSlot4);
		EI->BindAction(WheelAction, ETriggerEvent::Started, this, &ARRPlayerController::OnWheel);
		EI->BindAction(RestartAction, ETriggerEvent::Started, this, &ARRPlayerController::OnRestart);
	}
	if (ULocalPlayer* LP = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Sub->AddMappingContext(Mapping, 0);
		}
	}
}

void ARRPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	CreateHUD();
}

void ARRPlayerController::CreateHUD()
{
	if (HUDWidget || !IsLocalController())
	{
		return;
	}
	HUDWidget = CreateWidget<URRHUDWidget>(this, HUDClass ? *HUDClass : URRHUDWidget::StaticClass());
	if (HUDWidget)
	{
		HUDWidget->SetStyle(HUDStyle.LoadSynchronous());
		HUDWidget->AddToViewport(0);
	}
}

bool ARRPlayerController::IsBotDriving() const
{
	const URRAutoplayComponent* Bot = FindComponentByClass<URRAutoplayComponent>();
	return Bot && Bot->IsBotActive();
}

IRRPlayerInput* ARRPlayerController::Avatar() const
{
	return IsBotDriving() ? nullptr : Cast<IRRPlayerInput>(GetPawn());
}

void ARRPlayerController::OnMove(const FInputActionValue& Value)
{
	if (IRRPlayerInput* A = Avatar())
	{
		A->RR_Move(Value.Get<FVector2D>());
	}
}

void ARRPlayerController::OnLook(const FInputActionValue& Value)
{
	if (IRRPlayerInput* A = Avatar())
	{
		const FVector2D D = Value.Get<FVector2D>() * LookDegreesPerCount * UFactoryFlowSubsystem::GetMouseSensitivity();
		A->RR_Look(FVector2D(D.X, UFactoryFlowSubsystem::GetInvertY() ? -D.Y : D.Y));
	}
}

void ARRPlayerController::OnMoveStop(const FInputActionValue&)
{
	if (IRRPlayerInput* A = Avatar())
	{
		A->RR_Move(FVector2D::ZeroVector);
	}
}

void ARRPlayerController::OnJump(const FInputActionValue&) { if (IRRPlayerInput* A = Avatar()) { A->RR_JumpPressed(); } }
void ARRPlayerController::OnJumpStop(const FInputActionValue&) { if (IRRPlayerInput* A = Avatar()) { A->RR_JumpReleased(); } }
void ARRPlayerController::OnPick(const FInputActionValue&) { if (IRRPlayerInput* A = Avatar()) { A->RR_Pick(); } }
void ARRPlayerController::OnEat(const FInputActionValue&) { if (IRRPlayerInput* A = Avatar()) { A->RR_Eat(); } }
void ARRPlayerController::OnToss(const FInputActionValue&) { if (IRRPlayerInput* A = Avatar()) { A->RR_Toss(); } }
void ARRPlayerController::Slot(int32 Index) { if (IRRPlayerInput* A = Avatar()) { A->RR_SelectSlot(Index); } }
void ARRPlayerController::OnSlot1(const FInputActionValue&) { Slot(0); }
void ARRPlayerController::OnSlot2(const FInputActionValue&) { Slot(1); }
void ARRPlayerController::OnSlot3(const FInputActionValue&) { Slot(2); }
void ARRPlayerController::OnSlot4(const FInputActionValue&) { Slot(3); }

void ARRPlayerController::OnWheel(const FInputActionValue& Value)
{
	if (IRRPlayerInput* A = Avatar())
	{
		A->RR_CycleSlot(Value.Get<float>() > 0.0f ? -1 : 1);
	}
}

void ARRPlayerController::OnRestart(const FInputActionValue&)
{
	if (IsBotDriving())
	{
		return;
	}
	if (IRRMatchInfo* Match = Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode()))
	{
		Match->RR_RequestRestart();
	}
}
