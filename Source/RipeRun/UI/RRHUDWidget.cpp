// Copyright Ripe Run. All Rights Reserved.

#include "UI/RRHUDWidget.h"
#include "Data/RRHUDStyle.h"
#include "Data/RRMatchConfig.h"
#include "Components/RRBasketComponent.h"
#include "Framework/RREventSubsystem.h"
#include "Interfaces/RRInterfaces.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/SizeBox.h"
#include "Components/Border.h"
#include "Components/BackgroundBlur.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "FactoryKit/FactoryFlowSubsystem.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "RipeRun"

namespace
{
	void SetImageSize(UImage* Img, const FVector2D& Size)
	{
		if (!Img) { return; }
		FSlateBrush Brush = Img->GetBrush();
		Brush.ImageSize = Size;
		Img->SetBrush(Brush);
	}

	template <typename SlotT>
	SlotT* Pad(SlotT* S, const FMargin& M)
	{
		if (S) { S->SetPadding(M); }
		return S;
	}

	FLinearColor WithAlpha(const FLinearColor& C, float A) { return FLinearColor(C.R, C.G, C.B, A); }

	float EaseOut(float A) { A = FMath::Clamp(A, 0.0f, 1.0f); return 1.0f - (1.0f - A) * (1.0f - A); }

	FText FruitName(ERRFruitType T)
	{
		switch (T)
		{
		case ERRFruitType::Spring: return LOCTEXT("Spring", "SPRING");
		case ERRFruitType::Wing: return LOCTEXT("Wing", "WING");
		case ERRFruitType::Frost: return LOCTEXT("Frost", "FROST");
		case ERRFruitType::Iron: return LOCTEXT("Iron", "IRON");
		case ERRFruitType::Golden: return LOCTEXT("Golden", "GOLDEN");
		default: return FText::GetEmpty();
		}
	}

	FText BandWord(ERRRipeBand B)
	{
		switch (B)
		{
		case ERRRipeBand::Ripe: return LOCTEXT("BandRipe", "RIPE");
		case ERRRipeBand::Overripe: return LOCTEXT("BandOver", "OVERRIPE");
		default: return LOCTEXT("BandGreen", "GREEN");
		}
	}
}

void URRHUDWidget::SetStyle(URRHUDStyle* InStyle)
{
	Style = InStyle ? InStyle : NewObject<URRHUDStyle>(this);
}

void URRHUDWidget::EnsureFonts()
{
	if (RegularFont.IsValid() || !Style)
	{
		return;
	}
	auto Build = [this](const TSoftObjectPtr<UFontFace>& Ref) -> TSharedPtr<FCompositeFont>
	{
		UFontFace* Face = Ref.LoadSynchronous();
		if (!Face)
		{
			return nullptr;
		}
		Faces.Add(Face);
		TSharedPtr<FCompositeFont> C = MakeShared<FCompositeFont>();
		FTypefaceEntry& E = C->DefaultTypeface.Fonts.Add_GetRef(FTypefaceEntry(TEXT("Regular")));
		E.Font = FFontData(Face);
		return C;
	};
	RegularFont = Build(Style->RegularFace);
	BoldFont = Build(Style->BoldFace);
	LogTitleFont = Build(Style->LogTitleFace);
	LogBodyFont = Build(Style->LogBodyFace);
}

UTextBlock* URRHUDWidget::LogTxt(const FText& Text, int32 Size, bool bTitle, const FLinearColor& Colour, int32 Tracking)
{
	UTextBlock* B = Txt(Text, Size, bTitle, Colour, Tracking);
	const TSharedPtr<FCompositeFont>& C = bTitle ? LogTitleFont : LogBodyFont;
	if (C.IsValid())
	{
		FSlateFontInfo F(C, Size, TEXT("Regular"));
		F.LetterSpacing = Tracking;
		B->SetFont(F);
	}
	B->SetShadowColorAndOpacity(FLinearColor(1.0f, 0.95f, 0.8f, 0.25f)); // ink on paper: a faint light emboss, not a drop shadow
	B->SetShadowOffset(FVector2D(0.0f, 1.0f));
	return B;
}

UTextBlock* URRHUDWidget::Txt(const FText& Text, int32 Size, bool bBold, const FLinearColor& Colour, int32 Tracking)
{
	UTextBlock* B = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	B->SetText(Text);
	EnsureFonts();
	FSlateFontInfo Font = B->GetFont();
	const TSharedPtr<FCompositeFont>& C = bBold ? BoldFont : RegularFont;
	if (C.IsValid())
	{
		Font = FSlateFontInfo(C, Size, TEXT("Regular"));
	}
	Font.Size = Size;
	Font.LetterSpacing = Tracking;
	Font.OutlineSettings.OutlineSize = 0;
	B->SetFont(Font);
	B->SetColorAndOpacity(FSlateColor(Colour));
	B->SetShadowOffset(Style->TextShadowOffset);
	B->SetShadowColorAndOpacity(Style->TextShadow);
	B->SetVisibility(ESlateVisibility::HitTestInvisible);
	return B;
}

UImage* URRHUDWidget::Blk(const FLinearColor& Colour, const FVector2D& Size)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.ImageSize = Size;
	Img->SetBrush(Brush);
	Img->SetColorAndOpacity(Colour);
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Img;
}

UHorizontalBox* URRHUDWidget::MakeLine(FLine& Out, float Width, float Thickness)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Out.Width = Width;
	Out.Thickness = Thickness;
	Out.Fill = Blk(Style->Accent, FVector2D(0.0f, Thickness));
	Out.Rest = Blk(Style->Track, FVector2D(Width, Thickness));
	if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Out.Fill)) { S->SetVerticalAlignment(VAlign_Center); }
	if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Out.Rest)) { S->SetVerticalAlignment(VAlign_Center); }
	return Row;
}

void URRHUDWidget::SetLine(const FLine& Line, float Alpha, const FLinearColor& Fill) const
{
	const float A = FMath::Clamp(Alpha, 0.0f, 1.0f);
	SetImageSize(Line.Fill, FVector2D(FMath::RoundToFloat(Line.Width * A), Line.Thickness));
	SetImageSize(Line.Rest, FVector2D(Line.Width - FMath::RoundToFloat(Line.Width * A), Line.Thickness));
	if (Line.Fill) { Line.Fill->SetColorAndOpacity(Fill); }
}

UCanvasPanelSlot* URRHUDWidget::Place(UWidget* W, const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position)
{
	UCanvasPanelSlot* S = Root->AddChildToCanvas(W);
	if (S)
	{
		S->SetAnchors(Anchors);
		S->SetAlignment(Alignment);
		S->SetPosition(Position);
		S->SetAutoSize(true);
	}
	return S;
}

void URRHUDWidget::AddFade(int32 Edge, float Extent, const FLinearColor& Colour, int32 Slices, TArray<UImage*>* Out)
{
	// Nested slices from the edge inward: overlapping coverage gives a smooth seamless falloff (Shift Supervisor recipe).
	const int32 N = FMath::Max(1, Slices);
	const float SliceAlpha = 1.0f - FMath::Pow(1.0f - FMath::Clamp(Colour.A, 0.0f, 0.99f), 1.0f / N);
	for (int32 I = 0; I < N; ++I)
	{
		UImage* Slice = Blk(WithAlpha(Colour, SliceAlpha), FVector2D(4.0f));
		UCanvasPanelSlot* S = Root->AddChildToCanvas(Slice);
		if (!S)
		{
			continue;
		}
		const float Depth = Extent * (I + 1) / N;
		switch (Edge)
		{
		case 0: S->SetAnchors(FAnchors(0, 0, 1, 0)); S->SetOffsets(FMargin(0, 0, 0, Depth)); break;
		case 1: S->SetAnchors(FAnchors(0, 1, 1, 1)); S->SetOffsets(FMargin(0, -Depth, 0, Depth)); break;
		case 2: S->SetAnchors(FAnchors(0, 0, 0, 1)); S->SetOffsets(FMargin(0, 0, Depth, 0)); break;
		default: S->SetAnchors(FAnchors(1, 0, 1, 1)); S->SetOffsets(FMargin(-Depth, 0, Depth, 0)); break;
		}
		if (Out)
		{
			Out->Add(Slice);
		}
	}
}

FLinearColor URRHUDWidget::TextColour(float Scale) const
{
	return WithAlpha(Style->Text, Style->Text.A * Scale);
}

FLinearColor URRHUDWidget::BandColour(ERRFruitType Type, ERRRipeBand Band) const
{
	if (Type == ERRFruitType::Golden)
	{
		return Style->Accent;
	}
	switch (Band)
	{
	case ERRRipeBand::Ripe: return Style->Accent;
	case ERRRipeBand::Overripe: return Style->Danger;
	default: return Style->Unripe;
	}
}

TSharedRef<SWidget> URRHUDWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		if (!Style)
		{
			Style = NewObject<URRHUDStyle>(this);
		}
		BuildTree();
	}
	return Super::RebuildWidget();
}

void URRHUDWidget::BuildTree()
{
	Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	const float M = Style->Margin;
	const FLinearColor Dimmed = TextColour(Style->SecondaryOpacity);

	// Soft edge scrims for contrast (no boxes), and a red edge vignette for hits.
	AddFade(0, Style->TopScrim, Style->Scrim, 28, nullptr);
	AddFade(1, Style->BottomScrim, Style->Scrim, 28, nullptr);
	TArray<UImage*> V;
	const FLinearColor Red = WithAlpha(Style->Danger, 0.75f);
	AddFade(2, 280.0f, Red, 18, &V);
	AddFade(3, 280.0f, Red, 18, &V);
	AddFade(0, 200.0f, Red, 14, &V);
	AddFade(1, 200.0f, Red, 14, &V);
	for (UImage* I : V)
	{
		I->SetRenderOpacity(0.0f);
		VignetteImages.Add(I);
	}

	// Top left (user 2026-11-17 references): a slate-and-gold plate with the lives as gems, the doubloons and the tide
	// timer, and under it a small tag plate with this island's goal and a gold progress hairline.
	auto MakePlate = [this](UWidget* Content, const FMargin& PlatePad) -> UBorder*
	{
		UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		if (UTexture2D* T = Style->PlateTexture.LoadSynchronous())
		{
			FSlateBrush Br; Br.DrawAs = ESlateBrushDrawType::Box; Br.Margin = FMargin(0.12f, 0.25f); Br.SetResourceObject(T); Br.ImageSize = FVector2D(512, 128);
			B->SetBrush(Br);
		}
		B->SetPadding(PlatePad);
		B->SetContent(Content);
		B->SetVisibility(ESlateVisibility::HitTestInvisible);
		return B;
	};
	auto Icon = [this](UTexture2D* T, float Size) -> UImage*
	{
		UImage* I = Blk(FLinearColor::White, FVector2D(Size));
		if (T) { I->SetBrushFromTexture(T, false); SetImageSize(I, FVector2D(Size)); }
		return I;
	};
	auto VDiv = [this]() -> UImage* { return Blk(WithAlpha(Style->Gold, 0.75f), FVector2D(2.0f, 32.0f)); };
	ObjectiveBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBox* PlateRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTexture2D* GemTex = Style->GemTexture.LoadSynchronous();
	const IRRMatchInfo* LivesMatch = GetWorld() ? Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode()) : nullptr;
	const int32 NumLives = LivesMatch && LivesMatch->RR_Config() ? LivesMatch->RR_Config()->MaxSeaFalls : 5;
	for (int32 I = 0; I < NumLives; ++I)
	{
		UImage* D = Icon(GemTex, 22.0f);
		if (UHorizontalBoxSlot* S = Pad(PlateRow->AddChildToHorizontalBox(D), FMargin(I == 0 ? 0.0f : 4.0f, 0, 0, 0))) { S->SetVerticalAlignment(VAlign_Center); }
		FallDots.Add(D);
	}
	if (UHorizontalBoxSlot* S = Pad(PlateRow->AddChildToHorizontalBox(VDiv()), FMargin(12, 0))) { S->SetVerticalAlignment(VAlign_Center); }
	if (UHorizontalBoxSlot* S = Pad(PlateRow->AddChildToHorizontalBox(Icon(Style->CoinTexture.LoadSynchronous(), 24.0f)), FMargin(0, 0, 6, 0))) { S->SetVerticalAlignment(VAlign_Center); }
	CoinText = Txt(FText::AsNumber(0), 22, true, Style->Gold, 20);
	if (UHorizontalBoxSlot* S = PlateRow->AddChildToHorizontalBox(CoinText)) { S->SetVerticalAlignment(VAlign_Center); }
	if (UHorizontalBoxSlot* S = Pad(PlateRow->AddChildToHorizontalBox(VDiv()), FMargin(12, 0))) { S->SetVerticalAlignment(VAlign_Center); }
	UVerticalBox* TimeCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	IslandText = Txt(LOCTEXT("Island", "ISLAND 1 / 8"), 12, false, WithAlpha(Style->Cream, 0.8f), 120);
	TimeCol->AddChildToVerticalBox(IslandText);
	TimerText = Txt(FText::FromString(TEXT("1:30")), 26, true, Style->Gold, 30);
	Pad(TimeCol->AddChildToVerticalBox(TimerText), FMargin(0, -4, 0, 0));
	if (UHorizontalBoxSlot* S = PlateRow->AddChildToHorizontalBox(TimeCol)) { S->SetVerticalAlignment(VAlign_Center); }
	ObjectiveBox->AddChildToVerticalBox(MakePlate(PlateRow, FMargin(22, 8, 26, 9)));
	// The goal tag: a small plate with a gem, this island's goal, and the route progress hairline.
	UVerticalBox* TagCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBox* TagRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UHorizontalBoxSlot* S = Pad(TagRow->AddChildToHorizontalBox(Icon(GemTex, 14.0f)), FMargin(0, 0, 8, 0))) { S->SetVerticalAlignment(VAlign_Center); }
	GoalText = Txt(FText::GetEmpty(), 16, false, Style->Cream, 30);
	if (UHorizontalBoxSlot* S = TagRow->AddChildToHorizontalBox(GoalText)) { S->SetVerticalAlignment(VAlign_Center); }
	TagCol->AddChildToVerticalBox(TagRow);
	Pad(TagCol->AddChildToVerticalBox(MakeLine(ProgressLine, Style->ProgressWidth, Style->Hairline)), FMargin(28, 6, 0, 0));
	Pad(ObjectiveBox->AddChildToVerticalBox(MakePlate(TagCol, FMargin(18, 6, 22, 8))), FMargin(0, 6, 0, 0))->SetHorizontalAlignment(HAlign_Left);
	ObjectiveBox->SetRenderOpacity(0.0f);
	Place(ObjectiveBox, FAnchors(0, 0), FVector2D(0, 0), FVector2D(M, M));

	// Bottom right: the basket row (icon + ripeness hairline per slot) and the selected slot's name.
	BasketBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	for (int32 I = 0; I < 4; ++I)
	{
		FSlotView View;
		View.Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		View.Icon = Blk(TextColour(0.2f), FVector2D(Style->SlotIcon, Style->SlotIcon));
		if (UVerticalBoxSlot* S = View.Box->AddChildToVerticalBox(View.Icon)) { S->SetHorizontalAlignment(HAlign_Center); }
		if (UVerticalBoxSlot* S = Pad(View.Box->AddChildToVerticalBox(MakeLine(View.Line, Style->SlotIcon, Style->Hairline)), FMargin(0, 8, 0, 0))) { S->SetHorizontalAlignment(HAlign_Center); }
		UTextBlock* Num = Txt(FText::AsNumber(I + 1), Style->LabelSize, false, Dimmed, 0);
		if (UVerticalBoxSlot* S = Pad(View.Box->AddChildToVerticalBox(Num), FMargin(0, 6, 0, 0))) { S->SetHorizontalAlignment(HAlign_Center); }
		if (UHorizontalBoxSlot* S = Pad(Row->AddChildToHorizontalBox(View.Box), FMargin(I == 0 ? 0.0f : Style->SlotGap, 0, 0, 0))) { S->SetVerticalAlignment(VAlign_Bottom); }
		SlotViews.Add(View);
		SlotPop.Add(0.0f);
	}
	if (UVerticalBoxSlot* S = BasketBox->AddChildToVerticalBox(Row)) { S->SetHorizontalAlignment(HAlign_Right); }
	BasketCaption = Txt(FText::GetEmpty(), Style->LabelSize, true, TextColour(), Style->LabelTracking);
	if (UVerticalBoxSlot* S = Pad(BasketBox->AddChildToVerticalBox(BasketCaption), FMargin(0, 10, 0, 0))) { S->SetHorizontalAlignment(HAlign_Right); }
	Place(BasketBox, FAnchors(1, 1), FVector2D(1, 1), FVector2D(-M, -M));

	// Bottom left: a quiet vertical legend (key glyph + label); a row brightens when that input fires
	// (back to this layout, user 2026-11-17: "put the controls like they were before in the gameplay").
	LegendBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	const TArray<TTuple<FName, FText, FText>> Rows = {
		MakeTuple(FName(TEXT("Move")), LOCTEXT("KMove", "WASD"), LOCTEXT("LMove", "Move")),
		MakeTuple(FName(TEXT("Look")), LOCTEXT("KLook", "MOUSE"), LOCTEXT("LLook", "Camera")),
		MakeTuple(FName(TEXT("Jump")), LOCTEXT("KJump", "SPACE"), LOCTEXT("LJump", "Jump")),
		MakeTuple(FName(TEXT("Pick")), LOCTEXT("KPick", "E"), LOCTEXT("LPick", "Pick")),
		MakeTuple(FName(TEXT("Eat")), LOCTEXT("KEat", "F"), LOCTEXT("LEat", "Eat")),
		MakeTuple(FName(TEXT("Toss")), LOCTEXT("KToss", "Q"), LOCTEXT("LToss", "Toss")),
		MakeTuple(FName(TEXT("Slot")), LOCTEXT("KSlot", "1-4"), LOCTEXT("LSlot", "Slot")),
	};
	for (const TTuple<FName, FText, FText>& R : Rows)
	{
		FLegendRow L;
		L.Id = R.Get<0>();
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		L.Key = Txt(R.Get<1>(), Style->LabelSize, true, TextColour(0.8f), 120);
		USizeBox* KeyW = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		KeyW->SetWidthOverride(Style->LegendKeyWidth);
		KeyW->SetContent(L.Key);
		Line->AddChildToHorizontalBox(KeyW);
		L.Label = Txt(R.Get<2>(), Style->LabelSize, false, Dimmed, 40);
		Pad(Line->AddChildToHorizontalBox(L.Label), FMargin(Style->LegendLabelGap, 0.0f, 0.0f, 0.0f));
		Pad(LegendBox->AddChildToVerticalBox(Line), FMargin(0, 3));
		Legend.Add(L);
	}
	Place(LegendBox, FAnchors(0, 1), FVector2D(0, 1), FVector2D(M, -M));

	// World prompt: small caps tag with an accent underline (one at a time).
	Prompt = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	PromptText = Txt(FText::GetEmpty(), Style->LabelSize, true, TextColour(), Style->LabelTracking);
	if (UVerticalBoxSlot* S = Prompt->AddChildToVerticalBox(PromptText)) { S->SetHorizontalAlignment(HAlign_Center); }
	PromptLine = Blk(Style->Accent, FVector2D(36.0f, Style->Hairline));
	if (UVerticalBoxSlot* S = Pad(Prompt->AddChildToVerticalBox(PromptLine), FMargin(0, 6, 0, 0))) { S->SetHorizontalAlignment(HAlign_Center); }
	Prompt->SetRenderOpacity(0.0f);
	Place(Prompt, FAnchors(0, 0), FVector2D(0.5f, 1.0f), FVector2D::ZeroVector);

	// "+1" popups.
	for (int32 I = 0; I < 4; ++I)
	{
		FPopup P;
		P.Text = Txt(FText::GetEmpty(), Style->BodySize, true, Style->Accent, 0);
		P.Text->SetRenderOpacity(0.0f);
		Place(P.Text, FAnchors(0, 0), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
		PopupTexts.Add(P.Text);
		Popups.Add(P);
	}

	// Centre transients: countdown, banner, notice.
	CountdownText = Txt(FText::GetEmpty(), Style->CountdownSize, false, TextColour(), 0);
	CountdownText->SetJustification(ETextJustify::Center);
	CountdownText->SetRenderOpacity(0.0f);
	Place(CountdownText, FAnchors(0.5f, 0.56f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

	Banner = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	// Goal banner (user 2026-11-17: "improve this white text"): carved gold with a dark outline, a gold gem divider,
	// and a cream story line, the same voice as the start screen.
	BannerTitle = Txt(Style->ObjectiveText, 54, true, Style->Gold, 60);
	{
		FSlateFontInfo F = BannerTitle->GetFont();
		F.OutlineSettings.OutlineSize = 3;
		F.OutlineSettings.OutlineColor = Style->GoldDark;
		BannerTitle->SetFont(F);
		BannerTitle->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.6f));
		BannerTitle->SetShadowOffset(FVector2D(2.0f, 3.0f));
	}
	if (UVerticalBoxSlot* S = Banner->AddChildToVerticalBox(BannerTitle)) { S->SetHorizontalAlignment(HAlign_Center); }
	if (UTexture2D* DivTex = Style->DividerTexture.LoadSynchronous())
	{
		UImage* Div = Blk(FLinearColor::White, FVector2D(440.0f, 22.0f));
		Div->SetBrushFromTexture(DivTex, false);
		SetImageSize(Div, FVector2D(440.0f, 22.0f));
		if (UVerticalBoxSlot* S = Pad(Banner->AddChildToVerticalBox(Div), FMargin(0, 2, 0, 2))) { S->SetHorizontalAlignment(HAlign_Center); }
	}
	BannerSub = Txt(Style->BannerSubText, 24, false, Style->Cream, 20);
	BannerSub->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.75f));
	BannerSub->SetShadowOffset(FVector2D(1.5f, 2.0f));
	if (UVerticalBoxSlot* S = Banner->AddChildToVerticalBox(BannerSub)) { S->SetHorizontalAlignment(HAlign_Center); }
	Banner->SetRenderOpacity(0.0f);
	Place(Banner, FAnchors(0.5f, Style->BannerHeightFraction), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

	NoticeText = Txt(FText::GetEmpty(), Style->BodySize, true, TextColour(), 80);
	NoticeText->SetRenderOpacity(0.0f);
	Place(NoticeText, FAnchors(0.5f, Style->BannerHeightFraction + 0.06f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

	// End screen (user 2026-11-17 references): the scene blurs and dims, a big carved-gold headline over a sunburst,
	// a story subtitle, a gold divider, one slate-and-gold stats plate (doubloon rating, time, doubloons, lives lost)
	// with gold dividers, and a plate button to play again.
	Dim = Blk(FLinearColor(0.0f, 0.01f, 0.015f, 0.45f), FVector2D(8.0f));
	Dim->SetRenderOpacity(0.0f);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Dim)) { S->SetAnchors(FAnchors(0, 0, 1, 1)); S->SetOffsets(FMargin(0)); }
	EndBlur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
	EndBlur->SetBlurStrength(0.0f);
	EndBlur->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(EndBlur)) { S->SetAnchors(FAnchors(0, 0, 1, 1)); S->SetOffsets(FMargin(0)); }
	EnsureFonts();
	auto PlateOf = [this](UWidget* Content, const FMargin& PlatePad) -> UBorder*
	{
		UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		if (UTexture2D* T = Style->PlateTexture.LoadSynchronous())
		{
			FSlateBrush Br; Br.DrawAs = ESlateBrushDrawType::Box; Br.Margin = FMargin(0.12f, 0.25f); Br.SetResourceObject(T); Br.ImageSize = FVector2D(512, 128);
			B->SetBrush(Br);
		}
		B->SetPadding(PlatePad);
		B->SetContent(Content);
		B->SetVisibility(ESlateVisibility::HitTestInvisible);
		return B;
	};
	auto Outline = [this](UTextBlock* T, int32 Size)
	{
		FSlateFontInfo F = T->GetFont();
		F.OutlineSettings.OutlineSize = Size;
		F.OutlineSettings.OutlineColor = Style->GoldDark;
		T->SetFont(F);
		T->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.55f));
		T->SetShadowOffset(FVector2D(2.0f, 3.0f));
	};
	EndPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UOverlay* TitleOver = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	StampImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Burst = Style->SunburstTexture.LoadSynchronous())
	{
		StampImg->SetBrushFromTexture(Burst, false);
		SetImageSize(StampImg, FVector2D(720.0f));
	}
	StampImg->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UOverlaySlot* OS = TitleOver->AddChildToOverlay(StampImg)) { OS->SetHorizontalAlignment(HAlign_Center); OS->SetVerticalAlignment(VAlign_Center); }
	EndTitle = LogTxt(FText::GetEmpty(), 104, true, Style->Gold, 40);
	Outline(EndTitle, 4);
	if (UOverlaySlot* OS = TitleOver->AddChildToOverlay(EndTitle)) { OS->SetHorizontalAlignment(HAlign_Center); OS->SetVerticalAlignment(VAlign_Center); }
	if (UVerticalBoxSlot* S = Pad(EndPanel->AddChildToVerticalBox(TitleOver), FMargin(0, -260, 0, -250))) { S->SetHorizontalAlignment(HAlign_Center); }
	EndReason = LogTxt(FText::GetEmpty(), 34, false, Style->Cream, 30);
	EndReason->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.7f));
	EndReason->SetShadowOffset(FVector2D(1.5f, 2.0f));
	if (UVerticalBoxSlot* S = Pad(EndPanel->AddChildToVerticalBox(EndReason), FMargin(0, 0, 0, 6))) { S->SetHorizontalAlignment(HAlign_Center); }
	if (UTexture2D* DivTex = Style->DividerTexture.LoadSynchronous())
	{
		UImage* Div = Blk(FLinearColor::White, FVector2D(560.0f, 28.0f));
		Div->SetBrushFromTexture(DivTex, false);
		SetImageSize(Div, FVector2D(560.0f, 28.0f));
		if (UVerticalBoxSlot* S = Pad(EndPanel->AddChildToVerticalBox(Div), FMargin(0, 4, 0, 18))) { S->SetHorizontalAlignment(HAlign_Center); }
	}
	// Stats plate.
	UHorizontalBox* Stats = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	auto Divider = [this, Stats]()
	{
		UImage* Sep = Blk(WithAlpha(Style->Gold, 0.7f), FVector2D(2.0f, 70.0f));
		if (UHorizontalBoxSlot* S = Pad(Stats->AddChildToHorizontalBox(Sep), FMargin(26, 0))) { S->SetVerticalAlignment(VAlign_Center); }
	};
	UVerticalBox* RateCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBox* Coins = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	for (int32 I = 0; I < 3; ++I)
	{
		UImage* C = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		C->SetBrush(FSlateBrush());
		C->SetDesiredSizeOverride(FVector2D(44.0f));
		C->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UHorizontalBoxSlot* S = Pad(Coins->AddChildToHorizontalBox(C), FMargin(4, 0))) { S->SetVerticalAlignment(VAlign_Center); }
		CoinImgs.Add(C);
	}
	CoinRow = Coins;
	if (UVerticalBoxSlot* S = RateCol->AddChildToVerticalBox(Coins)) { S->SetHorizontalAlignment(HAlign_Center); }
	if (UVerticalBoxSlot* S = Pad(RateCol->AddChildToVerticalBox(LogTxt(LOCTEXT("SRate", "Rating"), 22, false, Style->Cream, 40)), FMargin(0, 4, 0, 0))) { S->SetHorizontalAlignment(HAlign_Center); }
	if (UHorizontalBoxSlot* S = Stats->AddChildToHorizontalBox(RateCol)) { S->SetVerticalAlignment(VAlign_Center); }
	const FText StatLabels[] = { LOCTEXT("STime", "Time"), LOCTEXT("SEaten", "Fruit eaten"), LOCTEXT("SCoins", "Doubloons"), LOCTEXT("SFalls", "Lives lost") };
	for (int32 I = 0; I < 4; ++I)
	{
		UTextBlock* Val = LogTxt(FText::GetEmpty(), 40, true, Style->Gold, 30);
		EndValues.Add(Val);
		if (I == 1)
		{
			continue; // fruit eaten is in the telemetry, not on the plate (three stats read at a glance)
		}
		Divider();
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UVerticalBoxSlot* S = Col->AddChildToVerticalBox(Val)) { S->SetHorizontalAlignment(HAlign_Center); }
		if (UVerticalBoxSlot* S = Pad(Col->AddChildToVerticalBox(LogTxt(StatLabels[I], 22, false, Style->Cream, 40)), FMargin(0, 0, 0, 0))) { S->SetHorizontalAlignment(HAlign_Center); }
		if (UHorizontalBoxSlot* S = Stats->AddChildToHorizontalBox(Col)) { S->SetVerticalAlignment(VAlign_Center); }
	}
	if (UVerticalBoxSlot* S = EndPanel->AddChildToVerticalBox(PlateOf(Stats, FMargin(54, 20, 54, 22)))) { S->SetHorizontalAlignment(HAlign_Center); }
	// The play-again plate: a gem bullet and the key.
	UHorizontalBox* Btn = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UTexture2D* G = Style->GemTexture.LoadSynchronous())
	{
		UImage* Bullet = Blk(FLinearColor::White, FVector2D(22.0f));
		Bullet->SetBrushFromTexture(G, false);
		SetImageSize(Bullet, FVector2D(22.0f));
		if (UHorizontalBoxSlot* S = Pad(Btn->AddChildToHorizontalBox(Bullet), FMargin(0, 0, 14, 0))) { S->SetVerticalAlignment(VAlign_Center); }
	}
	EndPrompt = LogTxt(LOCTEXT("Restart", "PLAY AGAIN   R"), 30, true, Style->Cream, 60);
	if (UHorizontalBoxSlot* S = Btn->AddChildToHorizontalBox(EndPrompt)) { S->SetVerticalAlignment(VAlign_Center); }
	if (UVerticalBoxSlot* S = Pad(EndPanel->AddChildToVerticalBox(PlateOf(Btn, FMargin(48, 12, 52, 14))), FMargin(0, 26, 0, 0))) { S->SetHorizontalAlignment(HAlign_Center); }
	EndCard = EndPanel;
	EndCard->SetRenderOpacity(0.0f);
	Place(EndCard, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
}

void URRHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (URREventSubsystem* E = URREventSubsystem::Get(this))
	{
		E->OnMatchState.AddDynamic(this, &URRHUDWidget::HandleMatchState);
		E->OnCountdown.AddDynamic(this, &URRHUDWidget::HandleCountdown);
		E->OnKey.AddDynamic(this, &URRHUDWidget::HandleKey);
		E->OnPrompt.AddDynamic(this, &URRHUDWidget::HandlePrompt);
		E->OnNotice.AddDynamic(this, &URRHUDWidget::HandleNotice);
		E->OnPicked.AddDynamic(this, &URRHUDWidget::HandlePicked);
		E->OnEaten.AddDynamic(this, &URRHUDWidget::HandleEaten);
		E->OnSeaFall.AddDynamic(this, &URRHUDWidget::HandleSeaFall);
		E->OnPlayerHit.AddDynamic(this, &URRHUDWidget::HandleHit);
		E->OnFrozen.AddDynamic(this, &URRHUDWidget::HandleFrozen);
		E->OnIsland.AddDynamic(this, &URRHUDWidget::HandleIsland);
		E->OnTimeBonus.AddDynamic(this, &URRHUDWidget::HandleTimeBonus);
		E->OnBandChanged.AddDynamic(this, &URRHUDWidget::HandleBand);
	}
}

bool URRHUDWidget::Project(const FVector& World, FVector2D& Out) const
{
	APlayerController* PC = GetOwningPlayer();
	return PC && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, World, Out, false);
}

void URRHUDWidget::Pulse(float Strength)
{
	VignetteStrength = FMath::Max(VignetteStrength, Strength);
}

void URRHUDWidget::ShowNotice(const FText& Text, bool bDanger)
{
	NoticeText->SetText(Text);
	NoticeText->SetColorAndOpacity(FSlateColor(bDanger ? Style->Danger : TextColour()));
	NoticeAge = 0.0f;
}

void URRHUDWidget::Popup(const FText& Text, const FVector& World, const FLinearColor& Colour)
{
	int32 Oldest = 0;
	for (int32 I = 1; I < Popups.Num(); ++I)
	{
		if (Popups[I].Age > Popups[Oldest].Age) { Oldest = I; }
	}
	if (!Popups.IsValidIndex(Oldest)) { return; }
	FPopup& P = Popups[Oldest];
	P.World = World;
	P.Age = 0.0f;
	P.Text->SetText(Text);
	P.Text->SetColorAndOpacity(FSlateColor(Colour));
}

void URRHUDWidget::HandleMatchState(ERRMatchState State, ERRDefeatReason Reason)
{
	if (State == ERRMatchState::Active)
	{
		ActiveAge = 0.0f;
		CountdownText->SetText(LOCTEXT("Go", "GO"));
		CountdownText->SetColorAndOpacity(FSlateColor(Style->Accent));
		CountdownAge = 0.0f;
	}
	else if (State == ERRMatchState::Victory || State == ERRMatchState::Defeat)
	{
		const IRRMatchInfo* Match = GetWorld() ? Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode()) : nullptr;
		const bool bWin = State == ERRMatchState::Victory;
		EndTitle->SetText(bWin ? LOCTEXT("Win", "Treasure Found") : (Reason == ERRDefeatReason::LostAtSea ? LOCTEXT("LoseSea", "Lost at Sea") : LOCTEXT("LoseTide", "The Tide Came In")));
		EndTitle->SetColorAndOpacity(FSlateColor(bWin ? Style->Gold : FLinearColor(1.0f, 0.42f, 0.24f, 1.0f)));
		StampImg->SetColorAndOpacity(bWin ? FLinearColor::White : FLinearColor(0.9f, 0.3f, 0.15f, 0.3f));
		{
			const int32 Won = bWin && Match ? FMath::Clamp(Match->RR_Stars(), 1, 3) : 0;
			UTexture2D* Full = Style->GemTexture.LoadSynchronous();      // the rating is in the HUD's gems
			UTexture2D* Empty = Style->GemEmptyTexture.LoadSynchronous();
			for (int32 I = 0; I < CoinImgs.Num(); ++I)
			{
				CoinImgs[I]->SetBrushFromTexture(I < Won ? Full : Empty, false);
				CoinImgs[I]->SetDesiredSizeOverride(FVector2D(40.0f));
			}
			CoinRow->SetVisibility(ESlateVisibility::HitTestInvisible); // defeat shows three empty doubloons
		}
		static const FText StarLines[] = { LOCTEXT("Star1", "A fair haul. More doubloons next voyage."), LOCTEXT("Star2", "A fine haul. One more doubloon to claim."), LOCTEXT("Star3", "A legendary haul. A true pirate.") };
		const int32 Stars = Match ? FMath::Clamp(Match->RR_Stars(), 1, 3) : 1;
		EndReason->SetText(bWin ? StarLines[Stars - 1]
			: (Reason == ERRDefeatReason::LostAtSea ? LOCTEXT("SeaWhy", "Too many hits and falls. Dodge the rings, jump the traps.") : LOCTEXT("TideWhy", "The tide ran out before the dig.")));
		EndPrompt->SetText(bWin ? LOCTEXT("Restart", "PLAY AGAIN   R") : LOCTEXT("TryAgain", "TRY AGAIN   R"));
		if (Match)
		{
			const int32 Secs = FMath::FloorToInt(Match->RR_Elapsed());
			EndValues[0]->SetText(FText::FromString(FString::Printf(TEXT("%d:%02d"), Secs / 60, Secs % 60)));
			EndValues[1]->SetText(FText::AsNumber(Match->RR_FruitEaten()));
			EndValues[2]->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Match->RR_Coins(), Match->RR_TotalCoins())));
			EndValues[3]->SetText(FText::AsNumber(Match->RR_Falls()));
		}
		EndAge = 0.0f;
		Prompt->SetRenderOpacity(0.0f);
		PromptAge = 100.0f;
	}
}

void URRHUDWidget::HandleCountdown(int32 SecondsLeft)
{
	bReady = true;
	if (SecondsLeft > 0)
	{
		CountdownText->SetText(FText::AsNumber(SecondsLeft));
		CountdownText->SetColorAndOpacity(FSlateColor(TextColour()));
		CountdownAge = 0.0f;
	}
}

void URRHUDWidget::HandleKey(FName KeyId)
{
	for (FLegendRow& L : Legend)
	{
		if (L.Id == KeyId)
		{
			L.Lit = Style->KeyLitSeconds;
		}
	}
}

void URRHUDWidget::HandlePrompt(FName PromptId, FText Text, FVector WorldLocation, bool bDanger)
{
	if (EndAge >= 0.0f)
	{
		return;
	}
	PromptText->SetText(Text);
	PromptText->SetColorAndOpacity(FSlateColor(bDanger ? Style->Danger : TextColour()));
	PromptLine->SetColorAndOpacity(bDanger ? Style->Danger : Style->Accent);
	PromptWorld = WorldLocation;
	PromptAge = 0.0f;
}

void URRHUDWidget::HandleNotice(FText Text, bool bDanger)
{
	ShowNotice(Text, bDanger);
}

void URRHUDWidget::HandlePicked(ERRFruitType Type, float Ripeness, int32 SlotIndex, FVector Location)
{
	Popup(LOCTEXT("PlusOne", "+1"), Location, Style->Accent);
	if (SlotPop.IsValidIndex(SlotIndex))
	{
		SlotPop[SlotIndex] = 1.0f;
	}
}

void URRHUDWidget::HandleEaten(ERRFruitType Type, ERRRipeBand Band, FVector Location, float Duration)
{
	if (Band == ERRRipeBand::Overripe)
	{
		Pulse(0.7f);
	}
}

void URRHUDWidget::HandleSeaFall(int32 Falls, FVector Location)
{
	Pulse(1.0f);
	const IRRMatchInfo* Match = GetWorld() ? Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode()) : nullptr;
	const int32 Max = Match && Match->RR_Config() ? Match->RR_Config()->MaxSeaFalls : 3;
	if (Falls < Max)
	{
		ShowNotice(FText::Format(LOCTEXT("Splash", "SPLASH  \u00B7  {0} LIVES LEFT"), FText::AsNumber(Max - Falls)), true);
	}
}

void URRHUDWidget::HandleHit(FVector Location, float Strength)
{
	Pulse(0.8f);
}

void URRHUDWidget::HandleFrozen(FVector Location, float Seconds)
{
	Pulse(0.5f);
}

void URRHUDWidget::HandleIsland(int32 Island, int32 Total)
{
	IslandText->SetText(FText::Format(LOCTEXT("IslandN", "ISLAND {0} / {1}"), FText::AsNumber(Island + 1), FText::AsNumber(Total)));
	ShownIsland = Island;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (const IRRCourse* Course = Cast<IRRCourse>(*It))
		{
			GoalText->SetText(Course->RR_IslandGoal(Island));
			GoalAge = 0.0f;
			break;
		}
	}
}

void URRHUDWidget::HandleTimeBonus(float Seconds, FVector Location)
{
	Popup(FText::Format(LOCTEXT("PlusTime", "+{0} S"), FText::AsNumber(FMath::RoundToInt(Seconds))), Location + FVector(0, 0, 140), Style->Accent);
}

void URRHUDWidget::HandleBand(int32 SlotIndex, ERRFruitType Type, ERRRipeBand Band)
{
	if (SlotPop.IsValidIndex(SlotIndex))
	{
		SlotPop[SlotIndex] = 1.0f;
	}
}

void URRHUDWidget::TickBasket(float Dt)
{
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const URRBasketComponent* B = Pawn ? Pawn->FindComponentByClass<URRBasketComponent>() : nullptr;
	if (!B)
	{
		return;
	}
	UTexture2D* Dot = Style->DotIcon.LoadSynchronous();
	const float Base = B->GetTuning().BaseRate;
	for (int32 I = 0; I < SlotViews.Num(); ++I)
	{
		FSlotView& V = SlotViews[I];
		SlotPop[I] = FMath::Max(0.0f, SlotPop[I] - Dt * 4.0f);
		const bool bSel = B->GetSelected() == I;
		const float Lift = bSel ? -Style->SelectedLift : 0.0f;
		const float Pop = 1.0f + 0.18f * FMath::Sin(SlotPop[I] * PI);
		V.Box->SetRenderTranslation(FVector2D(0.0f, Lift));
		V.Box->SetRenderScale(FVector2D(Pop));
		if (I >= B->Num() || B->IsEmptySlot(I))
		{
			if (Dot)
			{
				V.Icon->SetBrushFromTexture(Dot, false);
			}
			SetImageSize(V.Icon, FVector2D(10.0f, 10.0f));
			V.Icon->SetColorAndOpacity(TextColour(bSel ? 0.6f : 0.25f));
			SetLine(V.Line, 0.0f, Style->Track);
			V.Line.Rest->SetColorAndOpacity(WithAlpha(Style->Track, Style->Track.A * (bSel ? 1.6f : 0.8f)));
			continue;
		}
		const FRRBasketSlot& S = B->GetSlot(I);
		const ERRRipeBand Band = B->BandOf(I);
		const FLinearColor C = BandColour(S.Type, Band);
		if (UTexture2D* Icon = Style->FruitIcons.FindRef(S.Type).LoadSynchronous())
		{
			V.Icon->SetBrushFromTexture(Icon, false);
		}
		SetImageSize(V.Icon, FVector2D(Style->SlotIcon, Style->SlotIcon));
		V.Icon->SetColorAndOpacity(WithAlpha(C, bSel ? 1.0f : 0.82f));
		// A neighbour speeding this fruit up makes its hairline breathe.
		const bool bBoosted = B->RateOf(I) > Base * 1.5f;
		const float Breathe = bBoosted ? 0.65f + 0.35f * FMath::Sin(Clock * 9.0f) : 1.0f;
		SetLine(V.Line, S.Type == ERRFruitType::Golden ? 1.0f : S.Ripeness, WithAlpha(C, Breathe));
		V.Line.Rest->SetColorAndOpacity(Style->Track);
	}
	const int32 Sel = B->GetSelected();
	if (!B->IsEmptySlot(Sel))
	{
		const FRRBasketSlot& S = B->GetSlot(Sel);
		const FText Caption = S.Type == ERRFruitType::Golden ? FruitName(S.Type)
			: FText::Format(LOCTEXT("Caption", "{0}  {1}"), FruitName(S.Type), BandWord(B->BandOf(Sel)));
		BasketCaption->SetText(Caption);
		BasketCaption->SetColorAndOpacity(FSlateColor(BandColour(S.Type, B->BandOf(Sel))));
	}
	else
	{
		BasketCaption->SetText(LOCTEXT("EmptyCaption", "EMPTY"));
		BasketCaption->SetColorAndOpacity(FSlateColor(TextColour(Style->SecondaryOpacity)));
	}
}

void URRHUDWidget::TickLegend(float Dt)
{
	const float LegendTarget = ActiveAge > Style->LegendDimAfter ? Style->LegendDimOpacity : 1.0f;
	LegendBox->SetRenderOpacity(FMath::FInterpTo(LegendBox->GetRenderOpacity(), LegendTarget, Dt, 3.0f));
	for (FLegendRow& L : Legend)
	{
		L.Lit = FMath::Max(0.0f, L.Lit - Dt);
		const float A = L.Lit > 0.0f ? 1.0f : 0.0f;
		L.Key->SetColorAndOpacity(FSlateColor(FMath::Lerp(TextColour(0.8f), Style->Accent, A)));
		L.Label->SetColorAndOpacity(FSlateColor(TextColour(FMath::Lerp(Style->SecondaryOpacity, 1.0f, A))));
	}
}

void URRHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const float Dt = InDeltaTime;
	Clock += Dt;
	const float Fade = FMath::Max(Style->FadeSeconds, 0.01f);
	const IRRMatchInfo* Match = GetWorld() ? Cast<IRRMatchInfo>(GetWorld()->GetAuthGameMode()) : nullptr;

	// FactoryKit: the start screen and intro own the screen; the HUD waits.
	const UFactoryFlowSubsystem* Flow = UFactoryFlowSubsystem::Get(this);
	const bool bFlowOpening = Flow && (Flow->GetState() == EFactoryFlowState::Menu || Flow->GetState() == EFactoryFlowState::Intro);
	// Opacity, not visibility: a collapsed widget stops ticking and would never come back.
	SetRenderOpacity(bFlowOpening ? 0.0f : 1.0f);
	if (bFlowOpening)
	{
		return;
	}

	// The goal line eases in on each new island (200 ms) and settles slightly dimmer than the objective.
	GoalAge += Dt;
	GoalText->SetRenderOpacity(0.9f * EaseOut(GoalAge / Fade));
	GoalText->SetRenderTranslation(FVector2D(0.0f, 6.0f * (1.0f - EaseOut(GoalAge / Fade))));

	// Countdown numbers: pop in, fade out within the second.
	CountdownAge += Dt;
	CountdownText->SetRenderOpacity(CountdownAge < 0.85f ? FMath::Clamp(1.0f - (CountdownAge - 0.55f) / 0.3f, 0.0f, 1.0f) : 0.0f);
	CountdownText->SetRenderScale(FVector2D(1.0f + 0.25f * (1.0f - EaseOut(CountdownAge / Fade))));

	// Banner: up during the countdown (the goal reads before GO), then 3 s more, then it gives way to the corner objective.
	if (bReady && ActiveAge < 0.0f)
	{
		ReadyAge += Dt;
		Banner->SetRenderOpacity(EaseOut(ReadyAge / Fade));
	}
	if (ActiveAge >= 0.0f)
	{
		ActiveAge += Dt;
		const float In = ReadyAge > 0.0f ? 1.0f : EaseOut(ActiveAge / Fade);
		const float Out = FMath::Clamp((ActiveAge - Style->BannerSeconds) / Fade, 0.0f, 1.0f);
		Banner->SetRenderOpacity(In * (1.0f - Out));
		Banner->SetRenderTranslation(FVector2D(0.0f, -30.0f * EaseOut(Out)));
		Banner->SetRenderScale(FVector2D(FMath::Lerp(1.0f, 0.82f, EaseOut(Out))));
		ObjectiveBox->SetRenderOpacity(EaseOut((ActiveAge - Style->BannerSeconds + 0.1f) / Fade));
	}

	if (Match)
	{
		// Timer: m:ss, danger tone in the last seconds.
		const float Left = Match->RR_TimeLeft();
		const int32 Secs = FMath::CeilToInt(Left);
		TimerText->SetText(FText::FromString(FString::Printf(TEXT("%d:%02d"), Secs / 60, Secs % 60)));
		const URRMatchConfig* C = Match->RR_Config();
		const bool bDanger = C && Left <= C->LowTimeSeconds && Match->RR_State() == ERRMatchState::Active;
		TimerText->SetColorAndOpacity(FSlateColor(bDanger ? WithAlpha(Style->Danger, 0.75f + 0.25f * FMath::Sin(Clock * 8.0f)) : Style->Gold));
		if (CoinText) { CoinText->SetText(FText::AsNumber(Match->RR_Coins())); }
		const int32 Falls = Match->RR_Falls();
		UTexture2D* Full = Style->GemTexture.LoadSynchronous();
		UTexture2D* Empty = Style->GemEmptyTexture.LoadSynchronous();
		for (int32 I = 0; I < FallDots.Num(); ++I)
		{
			// A lost life empties its gem (the reference's empty diamonds).
			const bool bUsed = I >= FallDots.Num() - Falls;
			if (UTexture2D* T = bUsed ? Empty : Full) { FallDots[I]->SetBrushFromTexture(T, false); SetImageSize(FallDots[I], FVector2D(22.0f)); }
		}
		const float Want = (float)Match->RR_Island() / FMath::Max(Match->RR_NumIslands() - 1, 1);
		ShownProgress = FMath::FInterpTo(ShownProgress, Want, Dt, 5.0f);
		SetLine(ProgressLine, ShownProgress, Style->Accent);
	}

	TickBasket(Dt);
	TickLegend(Dt);

	// World prompt: follows its anchor, fades in and out, yields to the banner.
	PromptAge += Dt;
	FVector2D P;
	const bool bBannerUp = (ActiveAge >= 0.0f && ActiveAge < Style->BannerSeconds + Fade) || NoticeAge < Style->NoticeSeconds; // prompts yield to banners and notices
	if (PromptAge < Style->PromptSeconds && !bBannerUp && Project(PromptWorld, P))
	{
		const float A = EaseOut(PromptAge / Fade) * FMath::Clamp((Style->PromptSeconds - PromptAge) / Fade, 0.0f, 1.0f);
		Prompt->SetRenderOpacity(A);
		if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(Prompt->Slot))
		{
			S->SetPosition(P - FVector2D(0.0f, 8.0f * (1.0f - A)));
		}
	}
	else
	{
		Prompt->SetRenderOpacity(0.0f);
		if (bBannerUp && PromptAge < Style->PromptSeconds)
		{
			PromptAge = 0.0f;
		}
	}

	// Notice under the banner line.
	NoticeAge += Dt;
	const float NA = EaseOut(NoticeAge / Fade) * FMath::Clamp((Style->NoticeSeconds - NoticeAge) / Fade, 0.0f, 1.0f);
	NoticeText->SetRenderOpacity((ActiveAge >= 0.0f && ActiveAge < Style->BannerSeconds + Fade) ? 0.0f : NA);

	// Popups rise and fade.
	for (FPopup& Pop : Popups)
	{
		Pop.Age += Dt;
		FVector2D S2;
		if (Pop.Age < Style->PopupSeconds && Project(Pop.World, S2))
		{
			const float A = Pop.Age / Style->PopupSeconds;
			Pop.Text->SetRenderOpacity(1.0f - A * A);
			if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(Pop.Text->Slot))
			{
				S->SetPosition(S2 - FVector2D(0.0f, Style->PopupRise * EaseOut(A)));
			}
		}
		else
		{
			Pop.Text->SetRenderOpacity(0.0f);
		}
	}

	// Vignette pulse.
	VignetteStrength = FMath::Max(0.0f, VignetteStrength - Dt * Style->VignetteDecay);
	for (UImage* I : VignetteImages)
	{
		I->SetRenderOpacity(VignetteStrength);
	}

	// End screen.
	if (EndAge >= 0.0f)
	{
		EndAge += Dt;
		const float A = EaseOut((EndAge - 0.35f) / (Fade * 2.0f));
		Dim->SetRenderOpacity(EaseOut(EndAge / (Fade * 2.0f)));
		if (EndBlur) { EndBlur->SetBlurStrength(8.0f * EaseOut(EndAge / (Fade * 3.0f))); }
		EndCard->SetRenderOpacity(A);
		EndCard->SetRenderTransform(FWidgetTransform(FVector2D(0.0f, 24.0f * (1.0f - A)), FVector2D(0.94f + 0.06f * A), FVector2D::ZeroVector, 0.0f));
		for (UWidget* W : { (UWidget*)ObjectiveBox.Get(), (UWidget*)BasketBox.Get(), (UWidget*)LegendBox.Get(), (UWidget*)NoticeText.Get() })
		{
			W->SetRenderOpacity(W->GetRenderOpacity() * (1.0f - A));
		}
	}
}

#undef LOCTEXT_NAMESPACE
