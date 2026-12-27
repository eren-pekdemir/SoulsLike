// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLGameplayAbility.h"
#include "SLGameplayTags.h"

#include "AbilitySystemComponent.h"
#include "GameFramework/Pawn.h"

bool USLGameplayAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                            const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
                                            const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)) return false;
	
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	if (!ASC) return false;
	
	// Karakter meşgulse başlama; ama iptal penceresi açıksa başla.
	FGameplayTagContainer BusyTags;
	if (!CanInterruptAttack()) BusyTags.AddTag(SLGameplayTags::State_Attacking);
	if (!CanInterruptDodge()) BusyTags.AddTag(SLGameplayTags::State_Dodging);
	if (!CanInterruptHitReact()) BusyTags.AddTag(SLGameplayTags::State_HitReact);
	BusyTags.AddTag(SLGameplayTags::State_Staggered);
	BusyTags.AddTag(SLGameplayTags::State_Down);

	const bool bBusy = ASC->HasAnyMatchingGameplayTags(BusyTags);

	const bool bCancelOpen = ASC->HasMatchingGameplayTag(
		SLGameplayTags::State_Window_Cancel);

	return !bBusy || bCancelOpen;
}

bool USLGameplayAbility::CheckCost(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	const APawn* Pawn = ActorInfo ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (Pawn && !Pawn->IsPlayerControlled())
	{
		return true;
	}
	return Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags);
}
