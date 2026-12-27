// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLBlockAbility.h"
#include "SLGameplayTags.h"
#include "Characters/SLCharacterBase.h"
#include "Animation/AnimMontage.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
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
	BlockedCount = 0;
	DeflectedCount = 0;
	bHeavyRecoil = false;
	bReleasedDuringRecoil = false;

	if (!BlockMontage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	PlayBlockMontage(NAME_None);
	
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

void USLBlockAbility::PlayBlockMontage(FName StartSection)
{
	UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, BlockMontage, 1.f, StartSection);
	Task->OnCompleted.AddDynamic(this, &USLBlockAbility::OnMontageFinished);
	Task->OnBlendOut.AddDynamic(this, &USLBlockAbility::OnMontageFinished);
	Task->OnInterrupted.AddDynamic(this, &USLBlockAbility::OnMontageFinished);
	Task->OnCancelled.AddDynamic(this, &USLBlockAbility::OnMontageFinished);
	Task->ReadyForActivation();
}

void USLBlockAbility::PlayHeavyRecoil()
{
	// Üst gövde block montajı durur (bitişi block'u bitirmesin), tüm vücut geri savrulma oynar
	bHeavyRecoil = true;
	bReleasedDuringRecoil = false;
	SetParrying(false);
	MontageStop(0.1f);

	UAbilityTask_PlayMontageAndWait* Task =
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, HeavyBlockMontage);
	Task->OnCompleted.AddDynamic(this, &USLBlockAbility::OnHeavyRecoilFinished);
	Task->OnBlendOut.AddDynamic(this, &USLBlockAbility::OnHeavyRecoilFinished);
	Task->OnInterrupted.AddDynamic(this, &USLBlockAbility::OnHeavyRecoilInterrupted);
	Task->OnCancelled.AddDynamic(this, &USLBlockAbility::OnHeavyRecoilInterrupted);
	Task->ReadyForActivation();
}

void USLBlockAbility::OnHeavyRecoilFinished()
{
	if (!bHeavyRecoil) return;   // bitiş ve kararma ikisi de gelir: bir kez
	bHeavyRecoil = false;
	if (bReleasedDuringRecoil)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		return;
	}
	PlayBlockMontage(FName("Loop"));   // tuş hâlâ basılı: block duruşuna dön
}

void USLBlockAbility::OnHeavyRecoilInterrupted()
{
	if (!bHeavyRecoil) return;
	bHeavyRecoil = false;
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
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
	if (bHeavyRecoil) return;
	MontageJumpToSection(FName("Parry"));
}

void USLBlockAbility::OnMontageFinished()
{
	if (bHeavyRecoil) return;   // üst gövde montajını savrulma için biz durdurduk
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLBlockAbility::OnBlocked(FGameplayEventData Payload)
{
	// Her darbede öbür animasyon: kılıç darbeleri Hit/Hit2, uçan kılıçlar Parry/Parry2
	static const FName Hit("Hit"), Hit2("Hit2"), Parry("Parry"), Parry2("Parry2");
	const AActor* Attacker = Payload.Instigator.Get();
	// Havadan iniş gibi ezici darbe: block tutar ama karakter tüm vücutla geriye savrulur
	if (IsCrushingBlow(Attacker) && HeavyBlockMontage && !bHeavyRecoil)
	{
		PlayHeavyRecoil();
		return;
	}
	if (bHeavyRecoil) return;   // savrulma yarıda kesilmez
	if (IsDeflection(Attacker))
	{
		MontageJumpToSection(PickAlternatingSection(DeflectedCount++, BlockMontage, Parry, Parry2));
		return;
	}
	MontageJumpToSection(PickAlternatingSection(BlockedCount++, BlockMontage, Hit, Hit2));
}

void USLBlockAbility::OnReleased(FGameplayEventData Payload)
{
	if (bHeavyRecoil)
	{
		bReleasedDuringRecoil = true;   // savrulma bitince block biter
		return;
	}
	MontageJumpToSection(FName("End"));
}

FName USLBlockAbility::PickAlternatingSection(int32 Count, const UAnimMontage* Montage, FName First, FName Second)
{
	const bool bHasSecond = Montage && Montage->IsValidSectionName(Second);
	return bHasSecond && Count % 2 == 1 ? Second : First;
}

bool USLBlockAbility::IsDeflection(const AActor* Attacker)
{
	return Attacker && !Attacker->IsA<ASLCharacterBase>();
}

bool USLBlockAbility::IsCrushingBlow(const AActor* Attacker)
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Attacker);
	return ASC && ASC->HasMatchingGameplayTag(SLGameplayTags::State_Attack_Crushing);
}
