// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/SLStatBarWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"

namespace
{
	const FLinearColor BarBackgroundColor(0.02f, 0.02f, 0.02f, 0.75f);
	const FLinearColor BarFrameColor(0.f, 0.f, 0.f, 0.9f);
	constexpr float BarFramePadding = 1.f;
}

void USLStatBarWidget::Setup(FVector2D InSize, const FLinearColor& InFillColor, const FLinearColor& InTrailColor)
{
	Size = InSize;
	FillColor = InFillColor;
	TrailColor = InTrailColor;
	if (Box)
	{
		Box->SetWidthOverride(Size.X);
		Box->SetHeightOverride(Size.Y);
		StyleBar(FillBar, FillColor);
		StyleBar(TrailBar, TrailColor);
	}
}

TSharedRef<SWidget> USLStatBarWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void USLStatBarWidget::BuildTree()
{
	// SizeBox > Border (ince siyah çerçeve) > Overlay [ iz barı, dolgu barı ]
	Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Box"));
	Box->SetWidthOverride(Size.X);
	Box->SetHeightOverride(Size.Y);
	WidgetTree->RootWidget = Box;

	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
	Frame->SetBrush(FSlateColorBrush(FLinearColor::White));
	Frame->SetBrushColor(BarFrameColor);
	Frame->SetPadding(FMargin(BarFramePadding));
	Box->AddChild(Frame);

	UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Stack"));
	Frame->SetContent(Stack);

	TrailBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("Trail"));
	FillBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("Fill"));
	for (UProgressBar* Bar : { TrailBar.Get(), FillBar.Get() })
	{
		UOverlaySlot* BarSlot = Stack->AddChildToOverlay(Bar);
		BarSlot->SetHorizontalAlignment(HAlign_Fill);
		BarSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// Arka plan yalnızca alttaki barda (üstteki şeffaf, iz görünsün)
	StyleBar(TrailBar, TrailColor);
	StyleBar(FillBar, FillColor);
	FProgressBarStyle TrailStyle = TrailBar->GetWidgetStyle();
	TrailStyle.BackgroundImage = FSlateColorBrush(BarBackgroundColor);
	TrailBar->SetWidgetStyle(TrailStyle);

	TrailBar->SetPercent(Trail);
	FillBar->SetPercent(Target);
}

void USLStatBarWidget::StyleBar(UProgressBar* Bar, const FLinearColor& Color)
{
	if (!Bar) return;
	// Düz renk dolgu, şeffaf arka plan (motorun varsayılan dokulu barı yerine)
	FProgressBarStyle Style = Bar->GetWidgetStyle();
	Style.BackgroundImage = FSlateColorBrush(FLinearColor::Transparent);
	Style.FillImage = FSlateColorBrush(FLinearColor::White);
	Style.MarqueeImage = FSlateColorBrush(FLinearColor::Transparent);
	Bar->SetWidgetStyle(Style);
	Bar->SetFillColorAndOpacity(Color);
	Bar->SetBarFillType(EProgressBarFillType::LeftToRight);
}

void USLStatBarWidget::SetPercent(float InPercent)
{
	const float NewTarget = FMath::Clamp(InPercent, 0.f, 1.f);
	if (NewTarget < Target - KINDA_SMALL_NUMBER)
	{
		TrailHoldTime = TrailDelay;   // yeni kayıp: iz bir süre beklesin
	}
	Target = NewTarget;
	if (Target > Trail) Trail = Target;   // dolarken iz beklemez

	if (FillBar) FillBar->SetPercent(Target);
	if (TrailBar) TrailBar->SetPercent(Trail);
}

void USLStatBarWidget::SetFillColor(const FLinearColor& InColor)
{
	FillColor = InColor;
	if (FillBar) FillBar->SetFillColorAndOpacity(InColor);
}

void USLStatBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (Trail <= Target) return;
	if (TrailHoldTime > 0.f)
	{
		TrailHoldTime -= InDeltaTime;
		return;
	}
	Trail = FMath::Max(Target, Trail - TrailSpeed * InDeltaTime);
	if (TrailBar) TrailBar->SetPercent(Trail);
}
