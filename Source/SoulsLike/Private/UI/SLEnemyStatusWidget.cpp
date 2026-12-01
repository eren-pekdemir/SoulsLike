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
	const FVector2D HealthSize(140.f, 6.f);
	const FVector2D GuardSize(140.f, 4.f);
	constexpr float BarGap = 3.f;

	const FLinearColor HealthColor(0.55f, 0.05f, 0.04f);
	const FLinearColor GuardColor(0.85f, 0.62f, 0.18f);
	const FLinearColor GuardCriticalColor(0.95f, 0.22f, 0.08f);
	const FLinearColor TrailColor(0.9f, 0.8f, 0.65f, 0.9f);

	// Denge bu oranın altına inince kritik (ağır vuruşla kırılabilir)
	constexpr float GuardCritical = 0.3f;
	// Son değişiklikten bu kadar sonra kaybolur (sn), görünme/kaybolma hızı (saniyede opaklık)
	constexpr float ShowAfterChange = 4.f;
	constexpr float FadeSpeed = 4.f;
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
	HealthBar->Setup(HealthSize, HealthColor, TrailColor);
	Column->AddChildToVerticalBox(HealthBar);

	GuardBar = WidgetTree->ConstructWidget<USLStatBarWidget>(USLStatBarWidget::StaticClass(), TEXT("Guard"));
	GuardBar->Setup(GuardSize, GuardColor, TrailColor);
	UVerticalBoxSlot* GuardSlot = Column->AddChildToVerticalBox(GuardBar);
	GuardSlot->SetPadding(FMargin(0.f, BarGap, 0.f, 0.f));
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
		GuardBar->SetFillColor(GuardRatio <= GuardCritical ? GuardCriticalColor : GuardColor);
	}

	const bool bShow = !Character->IsDead() && (IsLockedByPlayer() || Now - LastChangeTime < ShowAfterChange);
	const float TargetOpacity = bShow ? 1.f : 0.f;
	SetRenderOpacity(FMath::FInterpConstantTo(GetRenderOpacity(), TargetOpacity, InDeltaTime, FadeSpeed));
}
