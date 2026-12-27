// Çekirdek: başlatma, kombo adımları, zincir seçimi. Öteki parçalar: SLMeleeAttackHit.cpp, SLMeleeAttackTiming.cpp, SLMeleeAttackWarp.cpp.

#include "Abilities/SLMeleeAttackAbility.h"

#include "Abilities/SLAbilityQuery.h"
#include "Abilities/SLAttributeSet.h"
#include "Abilities/SLDodgeAbility.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "SLGameplayTags.h"

USLMeleeAttackAbility::USLMeleeAttackAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void USLMeleeAttackAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	bHadContact = false;

	// Önünde yerde yatan ya da Sha Chi'si kırılmış düşman varsa ağır saldırı yerine bitirici
	if (AttackType == ESLAttackType::Heavy && OpensWithFinisher() && TryOpeningFinisher())
	{
		return;
	}

	PickNextChain();
	if (GetActiveSteps().IsEmpty() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	const AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (USLCombatComponent* CombatComp = AvatarActor ? AvatarActor->FindComponentByClass<USLCombatComponent>() : nullptr)
	{
		WeaponHitHandle = CombatComp->OnWeaponHit.AddUObject(this, &USLMeleeAttackAbility::OnWeaponHit);
		TraceEndedHandle = CombatComp->OnWeaponTraceEnded.AddUObject(this, &USLMeleeAttackAbility::OpenCancelWindow);
	}

	// Atılma saldırısı kaçışın içinden başladıysa kaçışı bitir; hız bulanıklığı
	if (bCanInterruptDodge)
	{
		if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(GetAvatarActorFromActorInfo()))
		{
			Moments->PlayZoomBlur(GetAvatarActorFromActorInfo());
		}
		SLAbilityQuery::CancelActive(GetAbilitySystemComponentFromActorInfo(), USLDodgeAbility::StaticClass());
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

	// Renkli vuruştan hemen önce montajdaki işaret: parlama (ve Skill 6'da ağır çekim)
	UAbilityTask_WaitGameplayEvent* FlashTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, SLGameplayTags::Event_Attack_Flash, nullptr, /*OnlyTriggerOnce*/ false, /*OnlyMatchExact*/ true);
	FlashTask->EventReceived.AddDynamic(this, &USLMeleeAttackAbility::OnAttackFlash);
	FlashTask->ReadyForActivation();
}

void USLMeleeAttackAbility::OnAttackFlash(FGameplayEventData Payload)
{
	const ESLAttackColor Color = GetEffectiveColor();
	if (Color == ESLAttackColor::None) return;

	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (USLCombatComponent* CombatComp = Avatar ? Avatar->FindComponentByClass<USLCombatComponent>() : nullptr)
	{
		CombatComp->PlayTelegraph(Color, /*bFirstStep*/ true, /*bHeavyVoice*/ false);
	}
	if (bFlashSlowMo)
	{
		if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(Avatar))
		{
			Moments->PlayAttackFlashMoment();
		}
	}
}

void USLMeleeAttackAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	ClearColorOverride();
	EndWindup();
	StopInputSteer();
	CloseCancelWindow();

	if (AActor* Avatar = GetAvatarActorFromActorInfo())
	{
		if (USLCombatComponent* CombatComp = Avatar->FindComponentByClass<USLCombatComponent>())
		{
			CombatComp->OnWeaponHit.Remove(WeaponHitHandle);
			CombatComp->OnWeaponTraceEnded.Remove(TraceEndedHandle);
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

	const FSLAttackStep& Step = GetActiveSteps()[Index];
	CloseCancelWindow();
	TracesInStep = CountWeaponTraces(Step.Montage);
	TracesEnded = 0;
	UpdateWarpTarget(Step);
	BeginInputSteer();

	BeginWindup(Step.Montage);
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	USLCombatComponent* CombatComp = Avatar ? Avatar->FindComponentByClass<USLCombatComponent>() : nullptr;
	if (CombatComp && TelegraphsAtStepStart())
	{
		// Adım başında yalnızca ses ipucu; renkli parlama Event.Attack.Flash ile vuruştan hemen önce
		CombatComp->PlayTelegraph(ESLAttackColor::None, Index == 0, AttackType == ESLAttackType::Heavy);
	}

	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Step.Montage, EffectivePlayRate());
	MontageTask->OnCompleted.AddDynamic(this, &USLMeleeAttackAbility::OnMontageFinished);
	MontageTask->OnBlendOut.AddDynamic(this, &USLMeleeAttackAbility::OnMontageFinished);
	MontageTask->OnInterrupted.AddDynamic(this, &USLMeleeAttackAbility::OnMontageFinished);
	MontageTask->OnCancelled.AddDynamic(this, &USLMeleeAttackAbility::OnMontageFinished);
	MontageTask->ReadyForActivation();
}

void USLMeleeAttackAbility::OnComboInput(FGameplayEventData Payload)
{
	bNextQueued = true;

	// Kılıç zaten vurduysa beklemeden devam (tempo)
	if (bCancelWindowOpen && IsPlayerOwned())
	{
		TryAdvanceCombo();
	}
}

void USLMeleeAttackAbility::OnHandoff(FGameplayEventData Payload)
{
	TryAdvanceCombo();
}

bool USLMeleeAttackAbility::TryAdvanceCombo()
{
	if (!bNextQueued) return false;                               // tıklama yoksa devam etme
	if (ComboIndex + 1 >= GetActiveSteps().Num()) return false;   // zincirin sonu
	if (!CommitAbilityCost(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo)) return false;

	ComboIndex++;
	PlayStep(ComboIndex);
	return true;
}

bool USLMeleeAttackAbility::IsPlayerOwned() const
{
	const APawn* Pawn = Cast<APawn>(GetAvatarActorFromActorInfo());
	return Pawn && Pawn->IsPlayerControlled();
}

void USLMeleeAttackAbility::OnMontageFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

TArray<FSLAttackStep> USLMeleeAttackAbility::GetExtraChainSteps() const
{
	TArray<FSLAttackStep> All;
	for (const FSLComboChain& Chain : ExtraChains) All.Append(Chain.Steps);
	return All;
}

float USLMeleeAttackAbility::EffectivePlayRate() const
{
	// Avatar hızlandırabilir (bossun ikinci evresi)
	const ASLCharacterBase* Avatar = CurrentActorInfo ? Cast<ASLCharacterBase>(CurrentActorInfo->AvatarActor.Get()) : nullptr;
	return PlayRate * (Avatar ? Avatar->GetAttackRateScale() : 1.f);
}

float USLMeleeAttackAbility::GetOpeningWindup() const
{
	float Shortest = -1.f;
	for (int32 Chain = 0; Chain < GetChainCount(); ++Chain)
	{
		const TArray<FSLAttackStep>& ChainSteps = Chain == 0 ? Steps : ExtraChains[Chain - 1].Steps;
		if (ChainSteps.IsEmpty()) continue;
		const float HitTime = FindFirstHitTime(ChainSteps[0].Montage);
		if (HitTime < 0.f) return -1.f;   // WeaponTrace'i olmayan açılış: uyarı versin
		const float Scaled = HitTime / FMath::Max(EffectivePlayRate(), 0.1f);
		if (Shortest < 0.f || Scaled < Shortest) Shortest = Scaled;
	}
	return Shortest;
}

const TArray<FSLAttackStep>& USLMeleeAttackAbility::GetActiveSteps() const
{
	if (ActiveChain > 0 && ExtraChains.IsValidIndex(ActiveChain - 1) && !ExtraChains[ActiveChain - 1].Steps.IsEmpty())
	{
		return ExtraChains[ActiveChain - 1].Steps;
	}
	return Steps;
}

void USLMeleeAttackAbility::PickNextChain()
{
	const int32 Count = GetChainCount();
	if (ForcedChain != INDEX_NONE)
	{
		ActiveChain = FMath::Clamp(ForcedChain, 0, Count - 1);
		ForcedChain = INDEX_NONE;
		return;
	}
	if (Count <= 1)
	{
		ActiveChain = 0;
		return;
	}

	const APawn* Pawn = Cast<APawn>(GetAvatarActorFromActorInfo());
	if (Pawn && Pawn->IsPlayerControlled())
	{
		// Oyuncu: sırayla. Her yeni sol tık serisi bir sonraki zinciri açar.
		ActiveChain = (ActiveChain + 1) % Count;
	}
	else
	{
		// Yapay zekâ: rastgele, aynısı art arda gelmez (okunabilir ama ezberlenemez)
		const int32 Offset = FMath::RandRange(1, Count - 1);
		ActiveChain = (ActiveChain + Offset) % Count;
	}
}
