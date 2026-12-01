// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Data/RRTypes.h"
#include "RRHUDStyle.generated.h"

class UFontFace;
class UTexture2D;

/** Every HUD style value (design guide 8.7.4). Arcade/casual theme row: Fredoka, one gold accent, one danger red. */
UCLASS(BlueprintType)
class RIPERUN_API URRHUDStyle : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	URRHUDStyle();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Type") TSoftObjectPtr<UFontFace> RegularFace = TSoftObjectPtr<UFontFace>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/Fonts/FF_RR_Cinzel.FF_RR_Cinzel")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Type") TSoftObjectPtr<UFontFace> BoldFace = TSoftObjectPtr<UFontFace>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/Fonts/FF_RR_Cinzel.FF_RR_Cinzel")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Type") int32 LabelSize = 14;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Type") int32 BodySize = 20;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Type") int32 HeadlineSize = 48;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Type") int32 CountdownSize = 120;
	/** Letter spacing for small caps labels (1/1000 em). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Type") int32 LabelTracking = 260;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Type") int32 HeadlineTracking = 300;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colour") FLinearColor Text;
	/** Soft drop shadow under every HUD text so it reads over bright sand, sky and water (no boxes, no outlines). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colour") FLinearColor TextShadow = FLinearColor(0.0f, 0.015f, 0.025f, 0.85f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colour") FVector2D TextShadowOffset = FVector2D(1.5f, 2.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colour") float SecondaryOpacity = 0.78f;
	/** Ripe gold #F2B33D: ripe / ready, objective, progress, the chest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colour") FLinearColor Accent;
	/** Red #E0503A: overripe, gulls, sea falls, last seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colour") FLinearColor Danger;
	/** Dim leaf green #8DB35A: green fruit only (never UI chrome). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colour") FLinearColor Unripe;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colour") FLinearColor Track;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colour") FLinearColor Scrim;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colour") float EndDimOpacity = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float Margin = 44.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float TopScrim = 170.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float BottomScrim = 230.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float ProgressWidth = 200.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float Hairline = 2.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float SlotIcon = 46.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float SlotGap = 22.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float SelectedLift = 8.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float BannerHeightFraction = 0.32f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") float FadeSeconds = 0.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") float BannerSeconds = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") float NoticeSeconds = 1.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") float PromptSeconds = 2.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") float LegendDimAfter = 10.0f;
	/** Legend key column width and the gap before the label (px at 1080p); fits "SPACE" with tracking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float LegendKeyWidth = 96.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout") float LegendLabelGap = 12.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") float LegendDimOpacity = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") float KeyLitSeconds = 0.3f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") float PopupSeconds = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") float PopupRise = 60.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion") float VignetteDecay = 2.2f;

	/** Fruit silhouettes for the basket (white on alpha, tinted by band). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Icons") TMap<ERRFruitType, TSoftObjectPtr<UTexture2D>> FruitIcons;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Icons") TSoftObjectPtr<UTexture2D> DotIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_Dot.T_RR_UI_Dot")));

	// ---- Themed end screen (design guide 2.5.16, user 2026-11-16): a captain's log on treasure-map parchment ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") TSoftObjectPtr<UTexture2D> EndPanelTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_Parchment.T_RR_UI_Parchment")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") TSoftObjectPtr<UTexture2D> StampTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_Stamp.T_RR_UI_Stamp")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") TSoftObjectPtr<UTexture2D> CoinTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_Coin.T_RR_UI_Coin")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") TSoftObjectPtr<UTexture2D> CoinEmptyTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_CoinEmpty.T_RR_UI_CoinEmpty")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") TSoftObjectPtr<UTexture2D> PlankTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_Plank.T_RR_UI_Plank")));
	/** Blackletter title face and old-print log face (OFL). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") TSoftObjectPtr<UFontFace> LogTitleFace = TSoftObjectPtr<UFontFace>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/Fonts/FF_RR_Cinzel.FF_RR_Cinzel")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") TSoftObjectPtr<UFontFace> LogBodyFace = TSoftObjectPtr<UFontFace>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/Fonts/FF_RR_Cinzel.FF_RR_Cinzel")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") FLinearColor Ink = FLinearColor(0.10f, 0.045f, 0.015f, 1.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") FLinearColor InkDim = FLinearColor(0.24f, 0.13f, 0.05f, 0.95f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") FLinearColor InkGold = FLinearColor(0.42f, 0.22f, 0.02f, 1.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") FLinearColor StampRed = FLinearColor(0.50f, 0.03f, 0.02f, 1.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") FLinearColor PlankText = FLinearColor(0.98f, 0.90f, 0.70f, 1.0f);
	// ---- Slate-and-gold theme (user 2026-11-17 references: carved gold title, sunburst, slate plates, gem diamonds) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Plates") TSoftObjectPtr<UTexture2D> PlateTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_Plate.T_RR_UI_Plate")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Plates") TSoftObjectPtr<UTexture2D> GemTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_Gem.T_RR_UI_Gem")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Plates") TSoftObjectPtr<UTexture2D> GemEmptyTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_GemEmpty.T_RR_UI_GemEmpty")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Plates") TSoftObjectPtr<UTexture2D> DividerTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_Divider.T_RR_UI_Divider")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Plates") TSoftObjectPtr<UTexture2D> SunburstTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/RipeRun/UI/T_RR_UI_Sunburst.T_RR_UI_Sunburst")));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Plates") FLinearColor Gold = FLinearColor(0.95f, 0.66f, 0.20f, 1.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Plates") FLinearColor GoldDark = FLinearColor(0.10f, 0.05f, 0.01f, 1.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Plates") FLinearColor Cream = FLinearColor(0.93f, 0.89f, 0.80f, 1.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "End") FVector2D EndPanelSize = FVector2D(980.0f, 700.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Copy") FText ObjectiveText = NSLOCTEXT("RR", "Objective", "DIG UP THE TREASURE");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Copy") FText BannerSubText = NSLOCTEXT("RR", "BannerSub", "Eat fruit to cross. Ripe is strongest.");
};
