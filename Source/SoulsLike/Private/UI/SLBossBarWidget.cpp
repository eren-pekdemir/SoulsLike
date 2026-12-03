// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/SLBossBarWidget.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLAttributeSet.h"
#include "Blueprint/WidgetTree.h"
#include "Characters/SLCharacterBase.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/SLStatBarWidget.h"

namespace
{
	const FVector2D BossBarHealthSize(600.f, 10.f);
	const FVector2D BossBarGuardSize(600.f, 4.f);
	const FLinearColor BossBarHealthColor(0.5f, 0.04f, 0.03f);
	const FLinearColor BossBarGuardColor(0.85f, 0.65f, 0.25f);
	const FLinearColor BossBarTrailColor(0.9f, 0.75f, 0.6f, 0.9f);
	constexpr float BossBarNameGap = 4.f;
	constexpr float BossBarFadeSpeed = 2.f;   // opaklık / sn
	constexpr int32 BossBarNameSize = 16;

	float BossBarRatio(const UAbilitySystemComponent* ASC, const FGameplayAttribute& Value, const FGameplayAttribute& Max)
	{
		const float MaxValue = ASC->GetNumericAttribute(Max);
		return MaxValue > 0.f ? ASC->GetNumericAttribute(Value) / MaxValue : 0.f;
	}
}

TSharedRef<SWidget> USLBossBarWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void USLBossBarWidget::BuildTree()
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BossColumn"));
	WidgetTree->RootWidget = Column;

	NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossName"));
	FSlateFontInfo Font = NameText->GetFont();
	Font.Size = BossBarNameSize;
	NameText->SetFont(Font);
	NameText->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.88f, 0.8f)));
	UVerticalBoxSlot* NameSlot = Column->AddChildToVerticalBox(NameText);
	NameSlot->SetPadding(FMargin(0.f, 0.f, 0.f, BossBarNameGap));

	HealthBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("BossHealth"));
	HealthBar->Setup(BossBarHealthSize, BossBarHealthColor, BossBarTrailColor);
	Column->AddChildToVerticalBox(HealthBar);

	GuardBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("BossGuard"));
	GuardBar->Setup(BossBarGuardSize, BossBarGuardColor, BossBarTrailColor);
	UVerticalBoxSlot* GuardSlot = Column->AddChildToVerticalBox(GuardBar);
	GuardSlot->SetPadding(FMargin(0.f, BossBarNameGap, 0.f, 0.f));

	SetRenderOpacity(0.f);
}

void USLBossBarWidget::SetBoss(ASLCharacterBase* InBoss, const FText& InName)
{
	Boss = InBoss;
	if (NameText) NameText->SetText(InName);
}

void USLBossBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const ASLCharacterBase* Target = Boss.Get();
	const bool bVisible = Target && !Target->IsDead();
	Opacity = FMath::FInterpConstantTo(Opacity, bVisible ? 1.f : 0.f, InDeltaTime, BossBarFadeSpeed);
	SetRenderOpacity(Opacity);

	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!ASC) return;
	if (HealthBar)
	{
		HealthBar->SetPercent(BossBarRatio(ASC, USLAttributeSet::GetHealthAttribute(), USLAttributeSet::GetMaxHealthAttribute()));
	}
	if (GuardBar)
	{
		GuardBar->SetPercent(BossBarRatio(ASC, USLAttributeSet::GetGuardAttribute(), USLAttributeSet::GetMaxGuardAttribute()));
	}
}
