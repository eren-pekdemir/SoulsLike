// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLBlockAbility.h"
#include "SLGameplayTags.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Pawn.h"

USLBlockAbility::USLBlockAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void USLBlockAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                      const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                      const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!BlockMontage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, BlockMontage);
	Task->OnCompleted.AddDynamic(this, &USLBlockAbility::OnMontageFinished);
	Task->OnBlendOut.AddDynamic(this, &USLBlockAbility::OnMontageFinished);
	Task->OnInterrupted.AddDynamic(this, &USLBlockAbility::OnMontageFinished);
	Task->OnCancelled.AddDynamic(this, &USLBlockAbility::OnMontageFinished);
	Task->ReadyForActivation();
	
	UAbilityTask_WaitGameplayEvent* BlockedTask =
	UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, SLGameplayTags::Event_Blocked);
	BlockedTask->EventReceived.AddDynamic(this, &USLBlockAbility::OnBlocked);
	BlockedTask->ReadyForActivation();

	// Her olay için ayrı bir dinleyici task gerekir
	UAbilityTask_WaitGameplayEvent* ReleasedTask =
		UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, SLGameplayTags::Event_Input_BlockReleased);
	ReleasedTask->EventReceived.AddDynamic(this, &USLBlockAbility::OnReleased);
	ReleasedTask->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* ParryTask =
		UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, SLGameplayTags::Event_ParrySuccess);
	ParryTask->EventReceived.AddDynamic(this, &USLBlockAbility::OnParrySuccess);
	ParryTask->ReadyForActivation();

	// Parry penceresi: yalnızca oyuncu, tuşa bastığı ilk anlarda
	const APawn* Pawn = Cast<APawn>(GetAvatarActorFromActorInfo());
	if (ParryWindow > 0.f && Pawn && Pawn->IsPlayerControlled())
	{
		SetParrying(true);
		UAbilityTask_WaitDelay* WindowTask = UAbilityTask_WaitDelay::WaitDelay(this, ParryWindow);
		WindowTask->OnFinish.AddDynamic(this, &USLBlockAbility::OnParryWindowEnd);
		WindowTask->ReadyForActivation();
	}
}

void USLBlockAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	SetParrying(false);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void USLBlockAbility::SetParrying(bool bParrying) const
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		// Sayaç değil sabit değer: üst üste basışlarda tag birikmez
		ASC->SetLooseGameplayTagCount(SLGameplayTags::State_Parrying, bParrying ? 1 : 0);
	}
}

void USLBlockAbility::OnParryWindowEnd()
{
	SetParrying(false);
}

void USLBlockAbility::OnParrySuccess(FGameplayEventData Payload)
{
	// Montajda "Parry" bölümü (W_Parry klibi, sonrası Loop) olmalı
	SetParrying(false);
	MontageJumpToSection(FName("Parry"));
}

void USLBlockAbility::OnMontageFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLBlockAbility::OnBlocked(FGameplayEventData Payload)
{
	MontageJumpToSection(FName("Hit"));
}

void USLBlockAbility::OnReleased(FGameplayEventData Payload)
{
	MontageJumpToSection(FName("End"));
}
