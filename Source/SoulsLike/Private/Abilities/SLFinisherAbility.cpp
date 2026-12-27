// Çekirdek: başlatma, eşli montajlar, hizalama. Öteki parçalar: SLFinisherTargeting.cpp, SLFinisherCamera.cpp.

#include "Abilities/SLFinisherAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AI/SLBossRules.h"
#include "Animation/AnimMontage.h"
#include "Characters/SLCharacterBase.h"
#include "Characters/SLEnemyCharacter.h"
#include "Engine/World.h"
#include "SLGameplayTags.h"
#include "TimerManager.h"

USLFinisherAbility::USLFinisherAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	SetAssetTags(FGameplayTagContainer(SLGameplayTags::Ability_Finisher));

	// Bitirici sırasında hasar alınmaz ve başka eylem başlamaz
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Invulnerable);
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Attacking);

	// Süren saldırıyı ve bloğu keser
	CancelAbilitiesWithTag.AddTag(SLGameplayTags::Ability_Attack);
	CancelAbilitiesWithTag.AddTag(SLGameplayTags::Ability_Block);

	ActivationBlockedTags.AddTag(SLGameplayTags::State_Dead);

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = SLGameplayTags::Event_Finisher;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

void USLFinisherAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	AActor* Attacker = GetAvatarActorFromActorInfo();
	AActor* Target = TriggerEventData ? const_cast<AActor*>(TriggerEventData->Target.Get()) : nullptr;
	ASLCharacterBase* Victim = Cast<ASLCharacterBase>(Target);

	// Hedef bu arada ölmüş olabilir (iki saldırgan aynı anda)
	const ESLFinisherPose Pose = Victim ? Victim->GetFinisherPose() : ESLFinisherPose::None;

	// Boss: bitirici canın bir kısmını alır, ancak kalan can yetmiyorsa öldürür. Kurban yerinde
	// (yerde ya da sendeleyerek) kalır, hasar kesik anında (ImpactTime) iner.
	const ASLEnemyCharacter* BossVictim = Cast<ASLEnemyCharacter>(Victim);
	const float BossDamage = BossVictim && BossVictim->IsBoss()
		? SLBossRules::FinisherDamage(Victim->GetMaxHealth(), BossVictim->GetBossFinisherDamageFraction())
		: 0.f;
	// Fatal attack yalnızca öldüren vuruşta açılıyorsa her zaman öldürür
	const bool bBossSurvives = !bOnlyOnKillingBlow && BossDamage > 0.f
		&& !SLBossRules::FinisherIsLethal(Victim->GetHealth(), BossDamage);

	const FSLFinisherEntry* Entry = PickFinisher(Pose, bBossSurvives && Pose == ESLFinisherPose::Standing);
	if (!Attacker || !Entry)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	LastFinisherTime = Attacker->GetWorld()->GetTimeSeconds();
	const bool bSlowMotion = bSlowMotionAlways || (bSlowMotionOnLastEnemy && IsLastEnemy(Attacker, Victim));
	BeginAlign(Attacker, Victim, *Entry);
	BeginCinematic(Attacker, Victim, *Entry, bSlowMotion);

	if (bBossSurvives)
	{
		// Ayaktaki infaz: boss saldıranla eşli, ölmeyen tepkiyi oynar
		if (Pose == ESLFinisherPose::Standing && Entry->BossVictimMontage) Victim->PlayAnimMontage(Entry->BossVictimMontage);
		// Saldıranın montajı bitene kadar yerinde: beyin meşgul sayar, faz geçişi bekler
		if (UAbilitySystemComponent* VictimASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Victim))
		{
			VictimASC->AddLooseGameplayTag(SLGameplayTags::State_BeingExecuted);
		}
		HeldBoss = Victim;
		TWeakObjectPtr<ASLCharacterBase> WeakVictim(Victim);
		TWeakObjectPtr<AActor> WeakAttacker(Attacker);
		Attacker->GetWorldTimerManager().SetTimer(BossImpactTimer,
			FTimerDelegate::CreateWeakLambda(Attacker, [WeakVictim, WeakAttacker, BossDamage]()
			{
				if (WeakVictim.IsValid()) WeakVictim->ApplyDirectDamage(BossDamage, WeakAttacker.Get());
			}),
			FMath::Max(Entry->ImpactTime, 0.01f), false);
	}
	else
	{
		// İki montaj aynı karede başlar: kurban ölür, saldıran bitirir
		Victim->DieByFinisher(Attacker, Entry->VictimMontage);
	}

	UAbilityTask_PlayMontageAndWait* MontageTask =
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Entry->AttackerMontage);
	MontageTask->OnCompleted.AddDynamic(this, &USLFinisherAbility::OnMontageCompleted);
	MontageTask->OnBlendOut.AddDynamic(this, &USLFinisherAbility::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &USLFinisherAbility::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &USLFinisherAbility::OnMontageInterrupted);
	MontageTask->ReadyForActivation();
}

void USLFinisherAbility::BeginAlign(AActor* Attacker, AActor* Victim, const FSLFinisherEntry& Entry)
{
	// Ayaktaki kurban saldırana döner. Yerdeki kurban döndürülmez: yatış pozu bitiricinin
	// başlangıç pozuyla aynı, döndürürsek beden yerde fırıl fırıl döner.
	FQuat VictimRot = Victim->GetActorQuat();
	const bool bRotateVictim = Entry.Pose == ESLFinisherPose::Standing;
	if (bRotateVictim)
	{
		FVector ToAttacker = Attacker->GetActorLocation() - Victim->GetActorLocation();
		ToAttacker.Z = 0.f;
		if (!ToAttacker.IsNearlyZero())
		{
			VictimRot = ToAttacker.Rotation().Quaternion();
		}
	}

	// Saldıran, kurbanın önünde Distance kadar uzakta, kurbana dönük durur
	const FVector VictimForward = VictimRot.GetForwardVector().GetSafeNormal2D();
	FVector TargetLocation = FinisherAttackerLocation(Victim->GetActorLocation(), VictimForward, Entry);
	TargetLocation.Z = Attacker->GetActorLocation().Z;   // yükseklik saldıranın kendi zemini

	FRotator TargetRotation = (-VictimForward).Rotation();
	TargetRotation.Yaw += Entry.AttackerYawOffset;

	AlignState.Attacker = Attacker;
	AlignState.Victim = Victim;
	AlignState.AttackerFrom = Attacker->GetActorTransform();
	AlignState.AttackerTo = FTransform(TargetRotation, TargetLocation);
	AlignState.VictimFrom = Victim->GetActorQuat();
	AlignState.VictimTo = VictimRot;
	AlignState.bRotateVictim = bRotateVictim;
	AlignState.StartTime = Attacker->GetWorld()->GetTimeSeconds();

	if (AlignDuration <= 0.f)
	{
		AlignState.StartTime -= 1.f;   // anında son konuma
		TickAlign();
		return;
	}

	TickAlign();
	Attacker->GetWorldTimerManager().SetTimer(AlignTimer,
		FTimerDelegate::CreateUObject(this, &USLFinisherAbility::TickAlign), 1.f / 60.f, true);
}

void USLFinisherAbility::TickAlign()
{
	AActor* Attacker = AlignState.Attacker.Get();
	AActor* Victim = AlignState.Victim.Get();
	if (!Attacker)
	{
		StopAlign();
		return;
	}

	const float Elapsed = Attacker->GetWorld()->GetTimeSeconds() - AlignState.StartTime;
	const float Linear = AlignDuration > 0.f ? FMath::Clamp(Elapsed / AlignDuration, 0.f, 1.f) : 1.f;
	const float Alpha = FMath::SmoothStep(0.f, 1.f, Linear);

	const FVector Location = FMath::Lerp(AlignState.AttackerFrom.GetLocation(), AlignState.AttackerTo.GetLocation(), Alpha);
	const FQuat Rotation = FQuat::Slerp(AlignState.AttackerFrom.GetRotation(), AlignState.AttackerTo.GetRotation(), Alpha);
	// Kurbanın kapsülü ölünce kapanıyor; çarpışma kontrolü olmadan yerleştir
	Attacker->SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);

	if (Victim && AlignState.bRotateVictim)
	{
		Victim->SetActorRotation(FQuat::Slerp(AlignState.VictimFrom, AlignState.VictimTo, Alpha));
	}

	if (Linear >= 1.f)
	{
		StopAlign();
	}
}

void USLFinisherAbility::StopAlign()
{
	if (AActor* Attacker = AlignState.Attacker.Get())
	{
		Attacker->GetWorldTimerManager().ClearTimer(AlignTimer);
	}
}

void USLFinisherAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	StopAlign();
	EndCinematic();
	if (ASLCharacterBase* Boss = HeldBoss.Get())
	{
		// Kırılma başına bir infaz: boss Sha Chi'si dolu kalkar
		Boss->EndExhaustion();
		if (UAbilitySystemComponent* BossASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss))
		{
			BossASC->RemoveLooseGameplayTag(SLGameplayTags::State_BeingExecuted);
		}
	}
	HeldBoss.Reset();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

FVector USLFinisherAbility::FinisherAttackerLocation(const FVector& VictimLocation, const FVector& VictimForward,
	const FSLFinisherEntry& Entry)
{
	const FVector Forward = VictimForward.GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	return VictimLocation + Forward * Entry.Distance + Right * Entry.SideOffset;
}

void USLFinisherAbility::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLFinisherAbility::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}
