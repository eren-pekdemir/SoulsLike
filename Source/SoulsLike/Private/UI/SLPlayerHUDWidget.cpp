// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/SLPlayerHUDWidget.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLAttributeSet.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/SLStatBarWidget.h"
#include "UI/SLBossBarWidget.h"
#include "UI/SLHudStyle.h"
#include "Engine/Texture2D.h"
#include "AI/SLEnemyBrainComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "EngineUtils.h"
#include "Combat/SLCinematicSubsystem.h"
#include "Components/TextBlock.h"

namespace
{
	// PBZ tarzı: sol altta ince barlar, ekranın ortası boş kalır
	const FVector2D HudScreenOffset(56.f, -56.f);
	const FVector2D HudHealthSize(300.f, 8.f);
	const FVector2D HudStaminaSize(200.f, 2.f);
	constexpr float HudBarGap = 4.f;
	const FVector2D HudFocusSize(300.f, 3.f);
	// Odak: dolarken sönük altın, bir hamleye yetince (yarım) altın, tam dolunca parlak
	const FLinearColor HudFocusDim(0.35f, 0.28f, 0.1f);
	const FLinearColor HudFocusReady(0.95f, 0.72f, 0.2f);
	const FLinearColor HudFocusFull(1.f, 0.95f, 0.75f);
	constexpr float HudFocusReadyRatio = 0.5f;
	constexpr float HudBossTopOffset = 42.f;
	constexpr float HudBossSearchInterval = 0.5f;
	// Ad kartı: ekranın ortasının biraz altında, geniş aralıklı büyük harfler
	constexpr float HudBannerY = 0.62f;
	constexpr int32 HudBannerTitleSize = 46;
	constexpr int32 HudBannerSubtitleSize = 18;
	constexpr int32 HudBannerTitleSpacing = 420;
	constexpr int32 HudBannerSubtitleSpacing = 260;
	const FLinearColor HudBannerTitleColor(0.95f, 0.9f, 0.8f);
	const FLinearColor HudBannerSubtitleColor(0.75f, 0.35f, 0.25f);
}

TSharedRef<SWidget> USLPlayerHUDWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void USLPlayerHUDWidget::BuildTree()
{
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas"));
	WidgetTree->RootWidget = Canvas;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Bars"));
	UCanvasPanelSlot* ColumnSlot = Canvas->AddChildToCanvas(Column);
	ColumnSlot->SetAnchors(FAnchors(0.f, 1.f));
	ColumnSlot->SetAlignment(FVector2D(0.f, 1.f));
	ColumnSlot->SetPosition(HudScreenOffset);
	ColumnSlot->SetAutoSize(true);

	HealthBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("Health"));
	HealthBar->Setup(HudHealthSize, SLHudStyle::Health, SLHudStyle::Trail);
	HealthBar->SetFillTexture(LoadObject<UTexture2D>(nullptr, SLHudStyle::BarTexturePath));
	Column->AddChildToVerticalBox(HealthBar);

	StaminaBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("Stamina"));
	StaminaBar->Setup(HudStaminaSize, SLHudStyle::Stamina, SLHudStyle::Trail);
	UVerticalBoxSlot* StaminaSlot = Column->AddChildToVerticalBox(StaminaBar);
	StaminaSlot->SetPadding(FMargin(0.f, HudBarGap, 0.f, 0.f));

	FocusBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("Focus"));
	FocusBar->Setup(HudFocusSize, HudFocusDim, SLHudStyle::Trail);
	UVerticalBoxSlot* FocusSlot = Column->AddChildToVerticalBox(FocusBar);
	FocusSlot->SetPadding(FMargin(0.f, HudBarGap, 0.f, 0.f));

	// Boss barı: üstte ortada, boss savaşa girene kadar görünmez
	BossBar = WidgetTree->ConstructWidget<USLBossBarWidget>(USLBossBarWidget::StaticClass(), TEXT("BossBar"));
	UCanvasPanelSlot* BossSlot = Canvas->AddChildToCanvas(BossBar);
	BossSlot->SetAnchors(FAnchors(0.5f, 0.f));
	BossSlot->SetAlignment(FVector2D(0.5f, 0.f));
	BossSlot->SetPosition(FVector2D(0.f, HudBossTopOffset));
	BossSlot->SetAutoSize(true);

	BuildBanner(Canvas);
}

void USLPlayerHUDWidget::BuildBanner(UCanvasPanel* Canvas)
{
	Banner = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Banner"));
	UCanvasPanelSlot* BannerSlot = Canvas->AddChildToCanvas(Banner);
	BannerSlot->SetAnchors(FAnchors(0.5f, HudBannerY));
	BannerSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	BannerSlot->SetAutoSize(true);

	auto MakeLine = [this](const TCHAR* Name, int32 Size, int32 Spacing, const FLinearColor& Color)
	{
		UTextBlock* Line = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = Line->GetFont();
		Font.Size = Size;
		Font.LetterSpacing = Spacing;
		Line->SetFont(Font);
		Line->SetColorAndOpacity(FSlateColor(Color));
		Line->SetShadowOffset(FVector2D(2.f, 2.f));
		Line->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		Line->SetJustification(ETextJustify::Center);
		UVerticalBoxSlot* LineSlot = Banner->AddChildToVerticalBox(Line);
		LineSlot->SetHorizontalAlignment(HAlign_Center);
		return Line;
	};
	BannerTitle = MakeLine(TEXT("BannerTitle"), HudBannerTitleSize, HudBannerTitleSpacing, HudBannerTitleColor);
	BannerSubtitle = MakeLine(TEXT("BannerSubtitle"), HudBannerSubtitleSize, HudBannerSubtitleSpacing, HudBannerSubtitleColor);
	Banner->SetVisibility(ESlateVisibility::Collapsed);
}

void USLPlayerHUDWidget::UpdateBanner()
{
	if (!Banner) return;
	const USLCinematicSubsystem* Cine = USLCinematicSubsystem::Get(this);
	FText Title, Subtitle;
	float Alpha = 0.f;
	if (!Cine || !Cine->GetBanner(Title, Subtitle, Alpha))
	{
		Banner->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	BannerTitle->SetText(Title.ToUpper());
	BannerSubtitle->SetText(Subtitle);
	Banner->SetRenderOpacity(Alpha);
	Banner->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void USLPlayerHUDWidget::UpdateBossBar(float DeltaTime)
{
	if (!BossBar || BossBar->HasBoss()) return;
	BossSearchCooldown -= DeltaTime;
	if (BossSearchCooldown > 0.f) return;
	BossSearchCooldown = HudBossSearchInterval;

	for (TActorIterator<ASLEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const USLEnemyBrainComponent* Brain = It->GetBrain();
		if (It->IsBoss() && !It->IsDead() && Brain && Brain->HasEngaged())
		{
			BossBar->SetBoss(*It, It->GetBossName());
			return;
		}
	}
}

void USLPlayerHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UpdateBossBar(InDeltaTime);
	UpdateBanner();

	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwningPlayerPawn());
	if (!ASC) return;

	if (HealthBar)
	{
		HealthBar->SetPercent(SLHudStyle::AttributeRatio(*ASC, USLAttributeSet::GetHealthAttribute(), USLAttributeSet::GetMaxHealthAttribute()));
	}
	if (StaminaBar)
	{
		StaminaBar->SetPercent(SLHudStyle::AttributeRatio(*ASC, USLAttributeSet::GetStaminaAttribute(), USLAttributeSet::GetMaxStaminaAttribute()));
	}
	if (FocusBar)
	{
		const float Focus = SLHudStyle::AttributeRatio(*ASC, USLAttributeSet::GetFocusAttribute(), USLAttributeSet::GetMaxFocusAttribute());
		FocusBar->SetPercent(Focus);
		FocusBar->SetFillColor(Focus >= 0.999f ? HudFocusFull : (Focus >= HudFocusReadyRatio ? HudFocusReady : HudFocusDim));
	}
}
