// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLMeleeAttackAbility.h"
#include "SLGameplayTags.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLAttributeSet.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatComponent.h"
#include "Camera/CameraShakeBase.h"
#include "GameFramework/PlayerController.h"

USLMeleeAttackAbility::USLMeleeAttackAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void USLMeleeAttackAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (Steps.IsEmpty() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	USLCombatComponent* CombatComp = GetAvatarActorFromActorInfo()->FindComponentByClass<USLCombatComponent>();
	if (CombatComp)
	{
		WeaponHitHandle = CombatComp->OnWeaponHit.AddUObject(this, &USLMeleeAttackAbility::OnWeaponHit);
	}

	ComboIndex = 0;
	PlayStep(0);

	UAbilityTask_WaitGameplayEvent* InputTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, ComboInputTag);
	InputTask->EventReceived.AddDynamic(this, &USLMeleeAttackAbility::OnComboInput);
	InputTask->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* HandoffTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, SLGameplayTags::Event_Combo_Handoff);
	HandoffTask->EventReceived.AddDynamic(this, &USLMeleeAttackAbility::OnHandoff);
	HandoffTask->ReadyForActivation();
}

void USLMeleeAttackAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (AActor* Avatar = GetAvatarActorFromActorInfo())
	{
		if (USLCombatComponent* CombatComp = Avatar->FindComponentByClass<USLCombatComponent>())
		{
			CombatComp->OnWeaponHit.Remove(WeaponHitHandle);
		}
	}
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
		
}

bool USLMeleeAttackAbility::CheckCost(const FGameplayAbilitySpecHandle Handle,
                                      const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	const USLAttributeSet* Set = ActorInfo->AbilitySystemComponent->GetSet<USLAttributeSet>();
	if (Set && Set->GetStamina() > 0.f)
	{
		return true;
	}
	
	return Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags);
}

void USLMeleeAttackAbility::PlayStep(int32 Index)
{
	bNextQueued = false;
	
	if (MontageTask)
	{
		MontageTask->EndTask();
	}

	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Steps[Index].Montage);
	MontageTask->OnCompleted.AddDynamic(this, &USLMeleeAttackAbility::OnMontageFinished);
	MontageTask->OnBlendOut.AddDynamic(this, &USLMeleeAttackAbility::OnMontageFinished);
	MontageTask->OnInterrupted.AddDynamic(this, &USLMeleeAttackAbility::OnMontageFinished);
	MontageTask->OnCancelled.AddDynamic(this, &USLMeleeAttackAbility::OnMontageFinished);
	MontageTask->ReadyForActivation();
}

void USLMeleeAttackAbility::OnComboInput(FGameplayEventData Payload)
{
	bNextQueued = true;
}

void USLMeleeAttackAbility::OnHandoff(FGameplayEventData Payload)
{
	if (!bNextQueued) return;                                  // tıklama yoksa devam etme
	if (ComboIndex + 1 >= Steps.Num()) return;         // zincirin sonu
	if (!CommitAbilityCost(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo)) return;

	ComboIndex++;
	PlayStep(ComboIndex);
}

void USLMeleeAttackAbility::OnMontageFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLMeleeAttackAbility::OnWeaponHit(AActor* Target, const FHitResult& Hit)
{
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!TargetASC || !DamageEffect) return;

	if (TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Invulnerable) ||
		TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Dead))
	{
		return;                                
	}

	if (!Steps.IsValidIndex(ComboIndex)) return;
	const FSLAttackStep& Step = Steps[ComboIndex];
	
	ASLCharacterBase* Avatar = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	ASLCharacterBase* TargetChar = Cast<ASLCharacterBase>(Target);

	FGameplayCueParameters CueParams;
	CueParams.Location = Hit.ImpactPoint;
	CueParams.Normal = Hit.ImpactNormal;
	CueParams.Instigator = GetAvatarActorFromActorInfo();

	// 0. Sonuca vurulan taraf karar verir (blok, ileride parry ve gard kırılması)
	const ESLHitResult Result = TargetChar ? TargetChar->ResolveHit(Avatar, AttackType) : ESLHitResult::Hit;
	if (Result == ESLHitResult::Blocked)
	{
		// Hasar yok: kısa donma, sert metal sarsıntısı, kıvılcım
		const float BlockStop = Step.HitStop * BlockHitStopScale;
		if (Avatar) Avatar->ApplyHitStop(BlockStop);
		if (TargetChar) TargetChar->ApplyHitStop(BlockStop);
		ShakePlayerCameras(BlockCameraShake, Step.ShakeScale, { Avatar, TargetChar });
		TargetASC->ExecuteGameplayCue(SLGameplayTags::GameplayCue_Block, CueParams);
		return;
	}
	if (Result == ESLHitResult::GuardBroken)
	{
		// Gard kırıldı: hasar yok, ödül sendeleme penceresi. Tam donma ve iki kat sarsıntı.
		if (Avatar) Avatar->ApplyHitStop(Step.HitStop);
		if (TargetChar) TargetChar->ApplyHitStop(Step.HitStop);
		ShakePlayerCameras(BlockCameraShake, Step.ShakeScale * 2.f, { Avatar, TargetChar });
		TargetASC->ExecuteGameplayCue(SLGameplayTags::GameplayCue_Block, CueParams);
		return;
	}

	// 1. Hasar
	FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(DamageEffect);
	Spec.Data->SetSetByCallerMagnitude(SLGameplayTags::Data_Damage, Step.Damage);
	GetAbilitySystemComponentFromActorInfo()->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC);

	// 2. Hitstop: saldıran da vurulan da bir an donar
	if (Avatar) Avatar->ApplyHitStop(Step.HitStop);
	if (TargetChar) TargetChar->ApplyHitStop(Step.HitStop);

	// 3. Kamera sarsıntısı
	ShakePlayerCameras(Step.CameraShake, Step.ShakeScale, { Avatar, TargetChar });

	// 4. Ses ve kıvılcım: GCN_Hit çarpma noktasında çalışır
	TargetASC->ExecuteGameplayCue(SLGameplayTags::GameplayCue_Hit, CueParams);

}

void USLMeleeAttackAbility::ShakePlayerCameras(TSubclassOf<UCameraShakeBase> Shake, float Scale,
	std::initializer_list<const ASLCharacterBase*> Characters)
{
	if (!Shake) return;

	// Vuran ya da vurulan oyuncuysa onun kamerası sarsılır (yapay zekâda controller oyuncu değildir)
	for (const ASLCharacterBase* Character : Characters)
	{
		if (!Character) continue;
		if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
		{
			PC->ClientStartCameraShake(Shake, Scale);
		}
	}
}

