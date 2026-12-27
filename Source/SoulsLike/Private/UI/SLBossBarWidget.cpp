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
#include "Engine/Texture2D.h"
#include "UI/SLStatBarWidget.h"
#include "UI/SLHudStyle.h"

namespace
{
	// PBZ tarzı: ince, uzun, sade. Ad küçük ve aralıklı; Sha Chi soldan sağa dolu, fırça dokulu, sağdan sola erir.
	const FVector2D BossBarHealthSize(520.f, 8.f);
	const FVector2D BossBarGuardSize(520.f, 8.f);
	constexpr float BossBarNameGap = 5.f;
	constexpr float BossBarGuardGap = 3.f;
	constexpr float BossBarFadeSpeed = 2.f;   // opaklık / sn
	constexpr int32 BossBarNameSize = 12;
	constexpr int32 BossBarNameSpacing = 180;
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
	Font.LetterSpacing = BossBarNameSpacing;
	NameText->SetFont(Font);
	NameText->SetColorAndOpacity(FSlateColor(SLHudStyle::NameText));
	NameText->SetShadowOffset(FVector2D(1.f, 1.f));
	NameText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	UVerticalBoxSlot* NameSlot = Column->AddChildToVerticalBox(NameText);
	NameSlot->SetPadding(FMargin(0.f, 0.f, 0.f, BossBarNameGap));

	HealthBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("BossHealth"));
	UTexture2D* BarTexture = LoadObject<UTexture2D>(nullptr, SLHudStyle::BarTexturePath);
	HealthBar->Setup(BossBarHealthSize, SLHudStyle::Health, SLHudStyle::Trail);
	HealthBar->SetFillTexture(BarTexture);
	Column->AddChildToVerticalBox(HealthBar);

	GuardBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("BossGuard"));
	GuardBar->Setup(BossBarGuardSize, SLHudStyle::ShaChi, SLHudStyle::Trail);
	GuardBar->SetFillTexture(BarTexture);
	UVerticalBoxSlot* GuardSlot = Column->AddChildToVerticalBox(GuardBar);
	GuardSlot->SetPadding(FMargin(0.f, BossBarGuardGap, 0.f, 0.f));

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
		HealthBar->SetPercent(SLHudStyle::AttributeRatio(*ASC, USLAttributeSet::GetHealthAttribute(), USLAttributeSet::GetMaxHealthAttribute()));
	}
	if (GuardBar)
	{
		const float Guard = SLHudStyle::AttributeRatio(*ASC, USLAttributeSet::GetGuardAttribute(), USLAttributeSet::GetMaxGuardAttribute());
		GuardBar->SetPercent(Guard);
		GuardBar->SetFillColor(SLHudStyle::ShaChiColor(Guard, Target->IsExhausted(), GetWorld()->GetRealTimeSeconds()));
	}
}
