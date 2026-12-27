// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/SLEvadeCounterAbility.h"

#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLSlashProjectile.h"
#include "Engine/World.h"
#include "SLGameplayTags.h"

USLEvadeCounterAbility::USLEvadeCounterAbility()
{
	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = SLGameplayTags::Event_EvadeSlash;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);

	// Kaçışın ortasında başlar; son kesikten sonra oyuncu hemen kaçabilir/saldırabilir
	bCanInterruptDodge = true;
	bCancelAfterLastSwing = true;
}

void USLEvadeCounterAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	CounterTarget = TriggerEventData ? const_cast<AActor*>(TriggerEventData->Instigator.Get()) : nullptr;
	SwingsStarted = 0;
	if (USLCombatComponent* Combat = ActorInfo && ActorInfo->AvatarActor.IsValid()
		? ActorInfo->AvatarActor->FindComponentByClass<USLCombatComponent>() : nullptr)
	{
		TraceBeganHandle = Combat->OnWeaponTraceBegan.AddUObject(this, &USLEvadeCounterAbility::FireWave);
	}
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

void USLEvadeCounterAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (USLCombatComponent* Combat = ActorInfo && ActorInfo->AvatarActor.IsValid()
		? ActorInfo->AvatarActor->FindComponentByClass<USLCombatComponent>() : nullptr)
	{
		Combat->OnWeaponTraceBegan.Remove(TraceBeganHandle);
	}
	TraceBeganHandle.Reset();
	CounterTarget.Reset();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void USLEvadeCounterAbility::FireWave()
{
	if (!CounterTarget.IsValid()) return;
	// Dalga yalnızca son kesikte: havaya kalkarken atılan geri darbe
	if (++SwingsStarted < GetTracesInStep()) return;

	ASLSlashProjectile::FireFromBlade(Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo()), CounterTarget.Get(), WaveClass,
		WaveDamage, WaveDamageEffect);
}
