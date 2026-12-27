// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/SLEnemyStatusWidget.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLAttributeSet.h"
#include "Blueprint/WidgetTree.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLLockOnComponent.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "UI/SLStatBarWidget.h"
#include "UI/SLHudStyle.h"

namespace
{
	const FVector2D StatusHealthSize(120.f, 4.f);
	const FVector2D StatusGuardSize(120.f, 2.f);
	constexpr float StatusBarGap = 2.f;
	// Son değişiklikten bu kadar sonra kaybolur (sn), görünme/kaybolma hızı (saniyede opaklık)
	constexpr float StatusShowAfterChange = 4.f;
	constexpr float StatusFadeSpeed = 4.f;
}

void USLEnemyStatusWidget::SetEnemy(ASLCharacterBase* InEnemy)
{
	Enemy = InEnemy;
	SetRenderOpacity(0.f);
}

TSharedRef<SWidget> USLEnemyStatusWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void USLEnemyStatusWidget::BuildTree()
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Bars"));
	WidgetTree->RootWidget = Column;

	HealthBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("Health"));
	HealthBar->Setup(StatusHealthSize, SLHudStyle::Health, SLHudStyle::Trail);
	Column->AddChildToVerticalBox(HealthBar);

	GuardBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("Guard"));
	GuardBar->Setup(StatusGuardSize, SLHudStyle::ShaChi, SLHudStyle::Trail);
	GuardBar->SetFillFromCenter(true);
	UVerticalBoxSlot* GuardSlot = Column->AddChildToVerticalBox(GuardBar);
	GuardSlot->SetPadding(FMargin(0.f, StatusBarGap, 0.f, 0.f));
}

bool USLEnemyStatusWidget::IsLockedByPlayer() const
{
	const APawn* Player = GetOwningPlayerPawn();
	const USLLockOnComponent* Lock = USLLockOnComponent::FindCached(Player, CachedLock);
	return Lock && Lock->GetTarget() == Enemy.Get();
}

void USLEnemyStatusWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const ASLCharacterBase* Character = Enemy.Get();
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);
	if (!Character || !ASC) return;

	const float Health = ASC->GetNumericAttribute(USLAttributeSet::GetHealthAttribute());
	const float Guard = ASC->GetNumericAttribute(USLAttributeSet::GetGuardAttribute());
	const float Now = GetWorld()->GetTimeSeconds();

	// Can ya da denge düştüyse "az önce dövüştü": bir süre görünür kal
	if ((LastHealth >= 0.f && Health < LastHealth) || (LastGuard >= 0.f && Guard < LastGuard))
	{
		LastChangeTime = Now;
	}
	LastHealth = Health;
	LastGuard = Guard;

	const float HealthRatio = SLHudStyle::AttributeRatio(*ASC, USLAttributeSet::GetHealthAttribute(), USLAttributeSet::GetMaxHealthAttribute());
	const float GuardRatio = SLHudStyle::AttributeRatio(*ASC, USLAttributeSet::GetGuardAttribute(), USLAttributeSet::GetMaxGuardAttribute());
	if (HealthBar) HealthBar->SetPercent(HealthRatio);
	if (GuardBar)
	{
		GuardBar->SetPercent(GuardRatio);
		GuardBar->SetFillColor(SLHudStyle::ShaChiColor(GuardRatio, Character->IsExhausted(), GetWorld()->GetRealTimeSeconds()));
	}

	const bool bShow = !Character->IsDead() && (IsLockedByPlayer() || Now - LastChangeTime < StatusShowAfterChange);
	const float TargetOpacity = bShow ? 1.f : 0.f;
	SetRenderOpacity(FMath::FInterpConstantTo(GetRenderOpacity(), TargetOpacity, InDeltaTime, StatusFadeSpeed));
}
