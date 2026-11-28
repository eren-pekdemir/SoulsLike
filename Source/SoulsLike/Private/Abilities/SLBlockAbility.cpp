// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLBlockAbility.h"
#include "SLGameplayTags.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"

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
