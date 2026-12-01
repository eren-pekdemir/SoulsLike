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

namespace
{
	const FVector2D StatusHealthSize(140.f, 6.f);
	const FVector2D StatusGuardSize(140.f, 4.f);
	constexpr float StatusBarGap = 3.f;

	const FLinearColor StatusHealthColor(0.55f, 0.05f, 0.04f);
	const FLinearColor StatusGuardColor(0.85f, 0.62f, 0.18f);
	const FLinearColor StatusGuardCriticalColor(0.95f, 0.22f, 0.08f);
	const FLinearColor StatusTrailColor(0.9f, 0.8f, 0.65f, 0.9f);

	// Denge bu oranın altına inince kritik (ağır vuruşla kırılabilir)
	constexpr float StatusGuardCritical = 0.3f;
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
	HealthBar->Setup(StatusHealthSize, StatusHealthColor, StatusTrailColor);
	Column->AddChildToVerticalBox(HealthBar);

	GuardBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("Guard"));
	GuardBar->Setup(StatusGuardSize, StatusGuardColor, StatusTrailColor);
	UVerticalBoxSlot* GuardSlot = Column->AddChildToVerticalBox(GuardBar);
	GuardSlot->SetPadding(FMargin(0.f, StatusBarGap, 0.f, 0.f));
}

bool USLEnemyStatusWidget::IsLockedByPlayer() const
{
	const APawn* Player = GetOwningPlayerPawn();
	const USLLockOnComponent* Lock = Player ? Player->FindComponentByClass<USLLockOnComponent>() : nullptr;
	return Lock && Lock->GetTarget() == Enemy.Get();
}

void USLEnemyStatusWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const ASLCharacterBase* Character = Enemy.Get();
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);
	if (!Character || !ASC) return;

	const float Health = ASC->GetNumericAttribute(USLAttributeSet::GetHealthAttribute());
	const float MaxHealth = ASC->GetNumericAttribute(USLAttributeSet::GetMaxHealthAttribute());
	const float Guard = ASC->GetNumericAttribute(USLAttributeSet::GetGuardAttribute());
	const float MaxGuard = ASC->GetNumericAttribute(USLAttributeSet::GetMaxGuardAttribute());
	const float Now = GetWorld()->GetTimeSeconds();

	// Can ya da denge düştüyse "az önce dövüştü": bir süre görünür kal
	if ((LastHealth >= 0.f && Health < LastHealth) || (LastGuard >= 0.f && Guard < LastGuard))
	{
		LastChangeTime = Now;
	}
	LastHealth = Health;
	LastGuard = Guard;

	const float HealthRatio = MaxHealth > 0.f ? Health / MaxHealth : 0.f;
	const float GuardRatio = MaxGuard > 0.f ? Guard / MaxGuard : 0.f;
	if (HealthBar) HealthBar->SetPercent(HealthRatio);
	if (GuardBar)
	{
		GuardBar->SetPercent(GuardRatio);
		GuardBar->SetFillColor(GuardRatio <= StatusGuardCritical ? StatusGuardCriticalColor : StatusGuardColor);
	}

	const bool bShow = !Character->IsDead() && (IsLockedByPlayer() || Now - LastChangeTime < StatusShowAfterChange);
	const float TargetOpacity = bShow ? 1.f : 0.f;
	SetRenderOpacity(FMath::FInterpConstantTo(GetRenderOpacity(), TargetOpacity, InDeltaTime, StatusFadeSpeed));
}
