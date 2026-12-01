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

namespace
{
	const FVector2D HudScreenOffset(48.f, 40.f);
	const FVector2D HudHealthSize(340.f, 12.f);
	const FVector2D HudStaminaSize(260.f, 7.f);
	constexpr float HudBarGap = 6.f;

	const FLinearColor HudHealthColor(0.45f, 0.03f, 0.03f);
	const FLinearColor HudStaminaColor(0.42f, 0.48f, 0.22f);
	const FLinearColor HudTrailColor(0.85f, 0.7f, 0.55f, 0.9f);

	float HudRatio(const UAbilitySystemComponent* ASC, const FGameplayAttribute& Value, const FGameplayAttribute& Max)
	{
		const float MaxValue = ASC->GetNumericAttribute(Max);
		return MaxValue > 0.f ? ASC->GetNumericAttribute(Value) / MaxValue : 0.f;
	}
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
	ColumnSlot->SetAnchors(FAnchors(0.f, 0.f));
	ColumnSlot->SetPosition(HudScreenOffset);
	ColumnSlot->SetAutoSize(true);

	HealthBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("Health"));
	HealthBar->Setup(HudHealthSize, HudHealthColor, HudTrailColor);
	Column->AddChildToVerticalBox(HealthBar);

	StaminaBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("Stamina"));
	StaminaBar->Setup(HudStaminaSize, HudStaminaColor, HudTrailColor);
	UVerticalBoxSlot* StaminaSlot = Column->AddChildToVerticalBox(StaminaBar);
	StaminaSlot->SetPadding(FMargin(0.f, HudBarGap, 0.f, 0.f));
}

void USLPlayerHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwningPlayerPawn());
	if (!ASC) return;

	if (HealthBar)
	{
		HealthBar->SetPercent(HudRatio(ASC, USLAttributeSet::GetHealthAttribute(), USLAttributeSet::GetMaxHealthAttribute()));
	}
	if (StaminaBar)
	{
		StaminaBar->SetPercent(HudRatio(ASC, USLAttributeSet::GetStaminaAttribute(), USLAttributeSet::GetMaxStaminaAttribute()));
	}
}
