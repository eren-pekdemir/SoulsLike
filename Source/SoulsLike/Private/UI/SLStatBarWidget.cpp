// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/SLStatBarWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Engine/Texture2D.h"

namespace
{
	const FLinearColor BarBackgroundColor(0.f, 0.f, 0.f, 0.45f);
	const FLinearColor BarFrameColor(0.f, 0.f, 0.f, 0.6f);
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
		StyleBar(FillBar, FillColor, FillTexture, Size);
		StyleBar(TrailBar, TrailColor, FillTexture, Size);
		StyleTrailBackground();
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

	StyleBar(TrailBar, TrailColor, FillTexture, Size);
	StyleBar(FillBar, FillColor, FillTexture, Size);
	StyleTrailBackground();

	TrailBar->SetPercent(Trail);
	FillBar->SetPercent(Target);
	SetFillFromCenter(bFromCenter);
}

void USLStatBarWidget::SetFillFromCenter(bool bInFromCenter)
{
	bFromCenter = bInFromCenter;
	const EProgressBarFillType::Type Fill = bFromCenter ? EProgressBarFillType::FillFromCenter : EProgressBarFillType::LeftToRight;
	if (FillBar) FillBar->SetBarFillType(Fill);
	if (TrailBar) TrailBar->SetBarFillType(Fill);
}

void USLStatBarWidget::SetFillTexture(UTexture2D* InTexture)
{
	FillTexture = InTexture;
	StyleBar(FillBar, FillColor, FillTexture, Size);
	StyleBar(TrailBar, TrailColor, FillTexture, Size);
	StyleTrailBackground();
}

void USLStatBarWidget::StyleTrailBackground()
{
	// Arka plan yalnızca alttaki barda (üstteki şeffaf, iz görünsün)
	if (!TrailBar) return;
	FProgressBarStyle TrailStyle = TrailBar->GetWidgetStyle();
	TrailStyle.BackgroundImage = FSlateColorBrush(BarBackgroundColor);
	TrailBar->SetWidgetStyle(TrailStyle);
}

void USLStatBarWidget::StyleBar(UProgressBar* Bar, const FLinearColor& Color, UTexture2D* Texture, const FVector2D& BarSize)
{
	if (!Bar) return;
	// Şeffaf arka plan; dolgu düz renk ya da dokulu (doku barın tamamına gerilir, dolgu onu keserek azalır)
	FProgressBarStyle Style = Bar->GetWidgetStyle();
	Style.BackgroundImage = FSlateColorBrush(FLinearColor::Transparent);
	if (Texture)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.Tiling = ESlateBrushTileType::NoTile;
		Brush.ImageSize = BarSize;
		Style.FillImage = Brush;
	}
	else
	{
		Style.FillImage = FSlateColorBrush(FLinearColor::White);
	}
	Style.MarqueeImage = FSlateColorBrush(FLinearColor::Transparent);
	Bar->SetWidgetStyle(Style);
	Bar->SetFillColorAndOpacity(Color);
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
