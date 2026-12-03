// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/SLPhaseShiftAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AI/SLEnemyBrainComponent.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "SLGameplayTags.h"

USLPhaseShiftAbility::USLPhaseShiftAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = SLGameplayTags::Event_Boss_PhaseChange;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

void USLPhaseShiftAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ASLCharacterBase* Boss = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	if (!ASC || !Boss)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Geçiş boyunca dokunulmaz; beyin meşgul sayar (seri görevi biter, yürümez)
	ASC->AddLooseGameplayTag(SLGameplayTags::State_Invulnerable);
	ASC->AddLooseGameplayTag(SLGameplayTags::State_PhaseShift);
	bInvulnerableActive = true;

	UStaticMeshComponent* Weapon = Boss->GetWeaponMesh();
	if (WeaponAura && Weapon && !Aura.IsValid())
	{
		Aura = UNiagaraFunctionLibrary::SpawnSystemAttached(WeaponAura, Weapon, NAME_None, FVector::ZeroVector,
			FRotator::ZeroRotator, FVector(AuraScale), EAttachLocation::SnapToTarget, /*bAutoDestroy*/ false,
			ENCPoolMethod::None);
	}
	if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(Boss))
	{
		Moments->PlayGuardBreakMoment(Boss, MomentHitStop, Boss->GetActorLocation());
	}

	if (Montage)
	{
		UAbilityTask_PlayMontageAndWait* Task =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage);
		Task->OnCompleted.AddDynamic(this, &USLPhaseShiftAbility::OnShiftFinished);
		Task->OnBlendOut.AddDynamic(this, &USLPhaseShiftAbility::OnShiftFinished);
		Task->OnInterrupted.AddDynamic(this, &USLPhaseShiftAbility::OnShiftFinished);
		Task->OnCancelled.AddDynamic(this, &USLPhaseShiftAbility::OnShiftFinished);
		Task->ReadyForActivation();
	}
	else
	{
		UAbilityTask_WaitDelay* Wait = UAbilityTask_WaitDelay::WaitDelay(this, FallbackDuration);
		Wait->OnFinish.AddDynamic(this, &USLPhaseShiftAbility::OnShiftFinished);
		Wait->ReadyForActivation();
	}
}

void USLPhaseShiftAbility::OnShiftFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLPhaseShiftAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (bInvulnerableActive)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(SLGameplayTags::State_Invulnerable);
			ASC->RemoveLooseGameplayTag(SLGameplayTags::State_PhaseShift);
		}
		bInvulnerableActive = false;

		// Faz 2: yeni seriler ve kişilik
		const AActor* Avatar = GetAvatarActorFromActorInfo();
		if (USLEnemyBrainComponent* Brain = Avatar ? Avatar->FindComponentByClass<USLEnemyBrainComponent>() : nullptr)
		{
			Brain->SetPhase(2);
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
