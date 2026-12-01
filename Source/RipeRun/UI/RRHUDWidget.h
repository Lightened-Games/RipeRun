// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Data/RRTypes.h"
#include "RRHUDWidget.generated.h"

class UCanvasPanel;
class UCanvasPanelSlot;
class UTextBlock;
class UImage;
class UHorizontalBox;
class UVerticalBox;
class UWidget;
class UFontFace;
class URRHUDStyle;
struct FCompositeFont;
struct FAnchors;

/**
 * The HUD (P21, design guide 8.7.0), built in C++ from URRHUDStyle. Normal play shows five things at most:
 * objective + island progress (top left), tide timer + falls (top right), the basket row (bottom right), the quiet
 * key legend (bottom left) and one contextual world prompt. Countdown, banner, notices, "+1" popups, the vignette
 * and end screens are transient. It only listens to the event bus and reads IRRMatchInfo; gameplay never touches it.
 */
UCLASS()
class RIPERUN_API URRHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetStyle(URRHUDStyle* InStyle);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	struct FLine
	{
		UImage* Fill = nullptr;
		UImage* Rest = nullptr;
		float Width = 100.0f;
		float Thickness = 2.0f;
	};
	struct FSlotView
	{
		UVerticalBox* Box = nullptr;
		UImage* Icon = nullptr;
		FLine Line;
	};
	struct FLegendRow
	{
		FName Id;
		UTextBlock* Key = nullptr;
		UTextBlock* Label = nullptr;
		float Lit = 0.0f;
	};
	struct FPopup
	{
		UTextBlock* Text = nullptr;
		FVector World = FVector::ZeroVector;
		float Age = 100.0f;
	};

	void BuildTree();
	void EnsureFonts();
	UTextBlock* Txt(const FText& Text, int32 Size, bool bBold, const FLinearColor& Colour, int32 Tracking = 0);
	UImage* Blk(const FLinearColor& Colour, const FVector2D& Size);
	UHorizontalBox* MakeLine(FLine& Out, float Width, float Thickness);
	void SetLine(const FLine& Line, float Alpha, const FLinearColor& Fill) const;
	UCanvasPanelSlot* Place(UWidget* W, const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position);
	void AddFade(int32 Edge, float Extent, const FLinearColor& Colour, int32 Slices, TArray<UImage*>* Out);
	FLinearColor TextColour(float Scale = 1.0f) const;
	FLinearColor BandColour(ERRFruitType Type, ERRRipeBand Band) const;
	bool Project(const FVector& World, FVector2D& Out) const;
	void Pulse(float Strength);
	void ShowNotice(const FText& Text, bool bDanger);
	void Popup(const FText& Text, const FVector& World, const FLinearColor& Colour);
	void TickBasket(float Dt);
	void TickLegend(float Dt);

	UFUNCTION() void HandleMatchState(ERRMatchState State, ERRDefeatReason Reason);
	UFUNCTION() void HandleCountdown(int32 SecondsLeft);
	UFUNCTION() void HandleKey(FName KeyId);
	UFUNCTION() void HandlePrompt(FName PromptId, FText Text, FVector WorldLocation, bool bDanger);
	UFUNCTION() void HandleNotice(FText Text, bool bDanger);
	UFUNCTION() void HandlePicked(ERRFruitType Type, float Ripeness, int32 SlotIndex, FVector Location);
	UFUNCTION() void HandleEaten(ERRFruitType Type, ERRRipeBand Band, FVector Location, float Duration);
	UFUNCTION() void HandleSeaFall(int32 Falls, FVector Location);
	UFUNCTION() void HandleHit(FVector Location, float Strength);
	UFUNCTION() void HandleFrozen(FVector Location, float Seconds);
	UFUNCTION() void HandleIsland(int32 Island, int32 Total);
	UFUNCTION() void HandleTimeBonus(float Seconds, FVector Location);
	UFUNCTION() void HandleBand(int32 SlotIndex, ERRFruitType Type, ERRRipeBand Band);

	UPROPERTY() TObjectPtr<URRHUDStyle> Style;
	UPROPERTY() TArray<TObjectPtr<UFontFace>> Faces;
	TSharedPtr<FCompositeFont> RegularFont;
	TSharedPtr<FCompositeFont> LogTitleFont;
	TSharedPtr<FCompositeFont> LogBodyFont;
	/** A text in the log faces (parchment end screen). */
	UTextBlock* LogTxt(const FText& Text, int32 Size, bool bTitle, const FLinearColor& Colour, int32 Tracking = 0);
	TSharedPtr<FCompositeFont> BoldFont;

	UPROPERTY() TObjectPtr<UCanvasPanel> Root;
	UPROPERTY() TArray<TObjectPtr<UImage>> VignetteImages;
	UPROPERTY() TObjectPtr<UImage> Dim;
	UPROPERTY() TObjectPtr<UVerticalBox> ObjectiveBox;
	UPROPERTY() TObjectPtr<UTextBlock> IslandText;
	UPROPERTY() TObjectPtr<UTextBlock> GoalText;
	float GoalAge = 100.0f;
	UPROPERTY() TObjectPtr<UTextBlock> TimerText;
	UPROPERTY() TArray<TObjectPtr<UImage>> FallDots;
	UPROPERTY() TObjectPtr<UTextBlock> CoinText;
	UPROPERTY() TObjectPtr<UVerticalBox> BasketBox;
	UPROPERTY() TObjectPtr<UTextBlock> BasketCaption;
	UPROPERTY() TObjectPtr<UVerticalBox> LegendBox;
	UPROPERTY() TObjectPtr<UTextBlock> CountdownText;
	UPROPERTY() TObjectPtr<UVerticalBox> Banner;
	UPROPERTY() TObjectPtr<UTextBlock> BannerTitle;
	UPROPERTY() TObjectPtr<UTextBlock> BannerSub;
	UPROPERTY() TObjectPtr<UTextBlock> NoticeText;
	UPROPERTY() TObjectPtr<UVerticalBox> Prompt;
	UPROPERTY() TObjectPtr<UTextBlock> PromptText;
	UPROPERTY() TObjectPtr<UImage> PromptLine;
	UPROPERTY() TObjectPtr<UVerticalBox> EndPanel;
	UPROPERTY() TObjectPtr<UWidget> EndCard;
	UPROPERTY() TObjectPtr<class UBackgroundBlur> EndBlur;
	UPROPERTY() TObjectPtr<UImage> StampImg;
	UPROPERTY() TArray<TObjectPtr<UImage>> CoinImgs;
	UPROPERTY() TObjectPtr<UWidget> CoinRow;
	UPROPERTY() TObjectPtr<UTextBlock> EndTitle;
	UPROPERTY() TObjectPtr<UTextBlock> EndReason;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> EndValues;
	UPROPERTY() TObjectPtr<UTextBlock> EndPrompt;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> PopupTexts;

	FLine ProgressLine;
	TArray<FSlotView> SlotViews;
	TArray<FLegendRow> Legend;
	TArray<FPopup> Popups;
	FVector PromptWorld = FVector::ZeroVector;
	float PromptAge = 100.0f;
	float Clock = 0.0f;
	float ActiveAge = -1.0f;
	float ReadyAge = 0.0f;
	bool bReady = false;
	float CountdownAge = 100.0f;
	float NoticeAge = 100.0f;
	float VignetteStrength = 0.0f;
	float EndAge = -1.0f;
	float ShownProgress = 0.0f;
	float ShownTime = 90.0f;
	int32 ShownIsland = 0;
	bool bTimerDanger = false;
	TArray<float> SlotPop;
};
