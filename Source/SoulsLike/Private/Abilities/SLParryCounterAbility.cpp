// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/SLParryCounterAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/SLAbilityQuery.h"
#include "Abilities/SLBlockAbility.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLSlashProjectile.h"
#include "Engine/World.h"
#include "SLGameplayTags.h"

USLParryCounterAbility::USLParryCounterAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = SLGameplayTags::Event_ParryCounter;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);

	// Kısa karşı saldırı anında başka darbe kesmesin
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Attacking);
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Invulnerable);
}

void USLParryCounterAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	AActor* Avatar = GetAvatarActorFromActorInfo();
	CounterTarget = TriggerEventData ? const_cast<AActor*>(TriggerEventData->Instigator.Get()) : nullptr;
	if (!Avatar || !CounterTarget.IsValid() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	StopBlocking();
	const FVector ToTarget = (CounterTarget->GetActorLocation() - Avatar->GetActorLocation()).GetSafeNormal2D();
	if (!ToTarget.IsNearlyZero()) Avatar->SetActorRotation(ToTarget.Rotation());

	if (CounterMontage)
	{
		UAbilityTask_PlayMontageAndWait* Task =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, CounterMontage, PlayRate);
		Task->OnCompleted.AddDynamic(this, &USLParryCounterAbility::OnMontageFinished);
		Task->OnBlendOut.AddDynamic(this, &USLParryCounterAbility::OnMontageFinished);
		Task->OnInterrupted.AddDynamic(this, &USLParryCounterAbility::OnMontageFinished);
		Task->OnCancelled.AddDynamic(this, &USLParryCounterAbility::OnMontageFinished);
		Task->ReadyForActivation();
	}

	UAbilityTask_WaitDelay* Delay = UAbilityTask_WaitDelay::WaitDelay(this, FireDelay / PlayRate);
	Delay->OnFinish.AddDynamic(this, &USLParryCounterAbility::FireSlash);
	Delay->ReadyForActivation();
}

void USLParryCounterAbility::FireSlash()
{
	if (!CounterTarget.IsValid()) return;
	ASLSlashProjectile::FireFromBlade(Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo()), CounterTarget.Get(), SlashClass,
		SlashDamage, DamageEffect);
	if (!CounterMontage) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLParryCounterAbility::OnMontageFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLParryCounterAbility::StopBlocking() const
{
	// Karşı saldırı gardı indirir; tuş hâlâ basılıysa oyuncu yeniden blok alır
	SLAbilityQuery::CancelActive(GetAbilitySystemComponentFromActorInfo(), USLBlockAbility::StaticClass());
}
