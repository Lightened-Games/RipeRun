// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RRPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class URRHUDWidget;
class URRHUDStyle;
struct FInputActionValue;

/** Runtime Enhanced Input (no template Input assets) routed to the pawn's IRRPlayerInput; creates the HUD on possess. */
UCLASS()
class RIPERUN_API ARRPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ARRPlayerController();

	UPROPERTY(EditAnywhere, Category = "HUD") TSubclassOf<URRHUDWidget> HUDClass;
	UPROPERTY(EditAnywhere, Category = "HUD") TSoftObjectPtr<URRHUDStyle> HUDStyle;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;

private:
	void CreateHUD();
	bool IsBotDriving() const;
	class IRRPlayerInput* Avatar() const;

	void OnMove(const FInputActionValue& Value);
	void OnMoveStop(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnJump(const FInputActionValue& Value);
	void OnJumpStop(const FInputActionValue& Value);
	void OnPick(const FInputActionValue& Value);
	void OnEat(const FInputActionValue& Value);
	void OnToss(const FInputActionValue& Value);
	void OnSlot1(const FInputActionValue& Value);
	void OnSlot2(const FInputActionValue& Value);
	void OnSlot3(const FInputActionValue& Value);
	void OnSlot4(const FInputActionValue& Value);
	void OnWheel(const FInputActionValue& Value);
	void OnRestart(const FInputActionValue& Value);
	void Slot(int32 Index);

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	/** Degrees of camera orbit per mouse count (times the menu's sensitivity). */
	UPROPERTY(EditAnywhere, Category = "Input") float LookDegreesPerCount = 0.12f;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PickAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> EatAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> TossAction;
	UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> SlotActions;
	UPROPERTY(Transient) TObjectPtr<UInputAction> WheelAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RestartAction;
	UPROPERTY(Transient) TObjectPtr<URRHUDWidget> HUDWidget;
};
