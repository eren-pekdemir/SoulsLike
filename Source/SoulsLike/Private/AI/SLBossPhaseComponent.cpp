// Fill out your copyright notice in the Description page of Project Settings.

#include "AI/SLBossPhaseComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Abilities/SLAttributeSet.h"
#include "AI/SLAttackTokenSubsystem.h"
#include "AI/SLBossRules.h"
#include "Characters/SLCharacterBase.h"
#include "Characters/SLEnemyCharacter.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "SLGameplayTags.h"
#include "TimerManager.h"

namespace
{
	// Yerde/sendelerken (bitirici sürüyor) faz geçişi bu aralıkla yeniden denenir (sn)
	constexpr float PhaseShiftRetryInterval = 0.2f;

	FAutoConsoleCommandWithWorldAndArgs GBossPhaseCommand(
		TEXT("SL.Boss.Phase"),
		TEXT("SL.Boss.Phase 2: tüm bossları hemen faz 2'ye geçirir (test)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World || (Args.Num() > 0 && Args[0] != TEXT("2"))) return;
			for (TActorIterator<ASLEnemyCharacter> It(World); It; ++It)
			{
				if (USLBossPhaseComponent* Phase = It->FindComponentByClass<USLBossPhaseComponent>())
				{
					Phase->ForcePhase2();
				}
			}
		}));
}

void USLBossPhaseComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		HealthHandle = ASC->GetGameplayAttributeValueChangeDelegate(USLAttributeSet::GetHealthAttribute())
			.AddUObject(this, &USLBossPhaseComponent::OnHealthChanged);
	}
}

void USLBossPhaseComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		ASC->GetGameplayAttributeValueChangeDelegate(USLAttributeSet::GetHealthAttribute()).Remove(HealthHandle);
	}
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RetryTimer);
	Super::EndPlay(EndPlayReason);
}

void USLBossPhaseComponent::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	const ASLCharacterBase* Boss = Cast<ASLCharacterBase>(GetOwner());
	if (!Boss) return;
	if (SLBossRules::ShouldStartPhaseShift(Data.OldValue, Data.NewValue, Boss->GetMaxHealth(), PhaseThreshold,
		bShifted || bPending))
	{
		bPending = true;
		TryStartShift();
	}
}

void USLBossPhaseComponent::ForcePhase2()
{
	if (bShifted) return;
	bPending = true;
	TryStartShift();
}

const FGameplayTagContainer& USLBossPhaseComponent::GetShiftWaitTags()
{
	static const FGameplayTagContainer WaitTags = FGameplayTagContainer::CreateFromArray(TArray<FGameplayTag>{
		SLGameplayTags::State_Down, SLGameplayTags::State_BeingExecuted });
	return WaitTags;
}

void USLBossPhaseComponent::TryStartShift()
{
	ASLCharacterBase* Boss = Cast<ASLCharacterBase>(GetOwner());
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	if (!bPending || !Boss || !ASC || Boss->IsDead()) return;

	// Bitirici ya da yere düşme sürüyor: kalkınca geç
	if (ASC->HasAnyMatchingGameplayTags(GetShiftWaitTags()))
	{
		GetWorld()->GetTimerManager().SetTimer(RetryTimer, this, &USLBossPhaseComponent::TryStartShift,
			PhaseShiftRetryInterval, false);
		return;
	}

	bPending = false;
	bShifted = true;

	// O an başlar: sersemlik, vurulma tepkisi, saldırı ne sürüyorsa kesilir
	Boss->ClearStaggerAndExhaustion();
	ASC->CancelAllAbilities();
	Boss->StopAnimMontage();
	if (USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(Boss))
	{
		Tokens->Release(Boss);
	}
	ASC->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(),
		ASC->GetNumericAttribute(USLAttributeSet::GetMaxGuardAttribute()));

	FGameplayEventData Payload;
	Payload.Instigator = Boss;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Boss, SLGameplayTags::Event_Boss_PhaseChange, Payload);
}
