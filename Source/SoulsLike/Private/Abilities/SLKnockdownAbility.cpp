// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLKnockdownAbility.h"

#include "AbilitySystemComponent.h"
#include "SLGameplayTags.h"
#include "Abilities/SLAttributeSet.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "GameFramework/Actor.h"

USLKnockdownAbility::USLKnockdownAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	SetAssetTags(FGameplayTagContainer(SLGameplayTags::Ability_Knockdown));
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Down);

	// Yere düşüş her şeyi keser: sendeleme, saldırı, blok, sarsılma
	CancelAbilitiesWithTag.AddTag(SLGameplayTags::Ability_Stagger);
	CancelAbilitiesWithTag.AddTag(SLGameplayTags::Ability_Attack);
	CancelAbilitiesWithTag.AddTag(SLGameplayTags::Ability_Block);

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = SLGameplayTags::Event_Knockdown;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

void USLKnockdownAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!KnockdownMontage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Düşüş animasyonu önden vurulmaya göre: saldırana dönük düşsün ki bitirici hizası tutsun
	FaceInstigator(TriggerEventData);

	UAbilityTask_PlayMontageAndWait* MontageTask =
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, KnockdownMontage);
	MontageTask->OnCompleted.AddDynamic(this, &USLKnockdownAbility::OnMontageCompleted);
	MontageTask->OnBlendOut.AddDynamic(this, &USLKnockdownAbility::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &USLKnockdownAbility::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &USLKnockdownAbility::OnMontageInterrupted);
	MontageTask->ReadyForActivation();

	UAbilityTask_WaitDelay* DelayTask = UAbilityTask_WaitDelay::WaitDelay(this, DownDuration);
	DelayTask->OnFinish.AddDynamic(this, &USLKnockdownAbility::OnDownTimeUp);
	DelayTask->ReadyForActivation();
}

void USLKnockdownAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	// Kendi kendine kalktıysa dengesi yarıdan başlasın (ölüm ya da iptal değilse)
	if (!bWasCancelled && ActorInfo)
	{
		if (UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get())
		{
			if (const USLAttributeSet* Set = ASC->GetSet<USLAttributeSet>())
			{
				ASC->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(),
					Set->GetMaxGuard() * GetUpGuardRatio);
			}
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void USLKnockdownAbility::OnDownTimeUp()
{
	MontageJumpToSection(FName("GetUp"));
}

void USLKnockdownAbility::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLKnockdownAbility::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void USLKnockdownAbility::FaceInstigator(const FGameplayEventData* TriggerEventData) const
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	const AActor* Attacker = TriggerEventData ? TriggerEventData->Instigator.Get() : nullptr;
	if (!Avatar || !Attacker) return;

	FVector ToAttacker = Attacker->GetActorLocation() - Avatar->GetActorLocation();
	ToAttacker.Z = 0.f;
	if (ToAttacker.IsNearlyZero()) return;

	Avatar->SetActorRotation(ToAttacker.Rotation());
}
