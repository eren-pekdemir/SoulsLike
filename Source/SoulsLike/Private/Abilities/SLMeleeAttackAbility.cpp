// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLMeleeAttackAbility.h"
#include "SLGameplayTags.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLAttributeSet.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/SLFinisherAbility.h"
#include "Abilities/SLDodgeAbility.h"
#include "Characters/SLCharacterBase.h"
#include "Characters/SLPlayerCharacter.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLLockOnComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "TimerManager.h"
#include "Camera/CameraShakeBase.h"
#include "GameFramework/PlayerController.h"
#include "MotionWarpingComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// Mıknatısı görmek için konsola: SL.Magnet.Debug 1
	// Yeşil küre = seçilen hedef, mavi küre = karakterin varacağı nokta, mesaj = mesafe
	TAutoConsoleVariable<int32> CVarMagnetDebug(
		TEXT("SL.Magnet.Debug"), 0,
		TEXT("Saldırı mıknatısının hedefini ve warp noktasını çiz (1 = açık)."));
}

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

	// Kural 1: önünde yerde yatan düşman varsa ağır saldırı yerine yer bitiricisi
	if (AttackType == ESLAttackType::Heavy && TryGroundFinisher())
	{
		return;
	}

	PickNextChain();
	if (GetActiveSteps().IsEmpty() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	USLCombatComponent* CombatComp = GetAvatarActorFromActorInfo()->FindComponentByClass<USLCombatComponent>();
	if (CombatComp)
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
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
			{
				if (Spec.IsActive() && Spec.Ability && Spec.Ability->IsA<USLDodgeAbility>())
				{
					ASC->CancelAbilityHandle(Spec.Handle);
				}
			}
		}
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
	if (USLCombatComponent* CombatComp = GetAvatarActorFromActorInfo()->FindComponentByClass<USLCombatComponent>())
	{
		CombatComp->PlayTelegraph(AttackType == ESLAttackType::Heavy, Index == 0);
	}

	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Step.Montage, PlayRate);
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

bool USLMeleeAttackAbility::CanMoveCancel() const
{
	return IsActive() && bCancelWindowOpen && !bNextQueued
		&& GetWorld()->GetTimeSeconds() - CancelWindowOpenTime >= MoveCancelDelay;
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

void USLMeleeAttackAbility::OnWeaponHit(AActor* Target, const FHitResult& Hit)
{
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!TargetASC || !DamageEffect) return;

	if (TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Invulnerable) ||
		TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Dead))
	{
		// Atılmanın dokunulmazlığına denk geldi: tam zamanında kaçış
		if (TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Dodging))
		{
			if (ASLCharacterBase* Evader = Cast<ASLCharacterBase>(Target))
			{
				Evader->OnAttackEvaded(GetAvatarActorFromActorInfo());
			}
		}
		return;
	}

	if (!GetActiveSteps().IsValidIndex(ComboIndex)) return;
	const FSLAttackStep& Step = GetActiveSteps()[ComboIndex];
	
	ASLCharacterBase* Avatar = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	ASLCharacterBase* TargetChar = Cast<ASLCharacterBase>(Target);

	FGameplayCueParameters CueParams;
	CueParams.Location = Hit.ImpactPoint;
	CueParams.Normal = Hit.ImpactNormal;
	CueParams.Instigator = GetAvatarActorFromActorInfo();

	// Kural 2: öldürücü vuruş bitiriciye dönüşür (bloklanan vuruş hasar vermez, öldüremez)
	if (TargetChar) bHadContact = true;
	const bool bBlockedByTarget = TargetChar && !bUnblockable && TargetChar->IsBlockingAgainst(Avatar);
	if (TargetChar && !bBlockedByTarget && Step.Damage >= TargetChar->GetHealth()
		&& TryLethalFinisher(TargetChar))
	{
		return;
	}

	// 0. Sonuca vurulan taraf karar verir (blok, ileride parry ve gard kırılması)
	const ESLHitResult Result = TargetChar ? TargetChar->ResolveHit(Avatar, AttackType, bUnblockable) : ESLHitResult::Hit;

	// Odak: saldıran (oyuncu) isabetle, savunan (oyuncu) parry ile kazanır
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	if (Avatar && GrantsFocus())
	{
		switch (Result)
		{
		case ESLHitResult::Hit:
		case ESLHitResult::Knockdown:
			Avatar->AddFocus(AttackType == ESLAttackType::Heavy ? Feel->FocusPerHeavyHit : Feel->FocusPerLightHit);
			break;
		case ESLHitResult::Blocked:     Avatar->AddFocus(Feel->FocusPerBlockedHit); break;
		case ESLHitResult::GuardBroken: Avatar->AddFocus(Feel->FocusPerGuardBreak); break;
		default: break;
		}
	}
	if (Result == ESLHitResult::Parried && TargetChar)
	{
		TargetChar->AddFocus(Feel->FocusPerParry);
	}
	if (Result == ESLHitResult::Blocked)
	{
		// Savunan geri kayar: saldıran ileri, savunan geri; temas korunur
		if (TargetChar) TargetChar->ApplyPushback(Avatar->GetActorLocation(),
			AttackType == ESLAttackType::Heavy ? Feel->BlockPushHeavy : Feel->BlockPushLight);
		// Hasar yok: kısa donma, sert metal sarsıntısı, kıvılcım
		const float BlockStop = Step.HitStop * BlockHitStopScale;
		if (Avatar) Avatar->ApplyHitStop(BlockStop);
		if (TargetChar) TargetChar->ApplyHitStop(BlockStop);
		ShakePlayerCameras(BlockCameraShake, Step.ShakeScale, { Avatar, TargetChar });
		TargetASC->ExecuteGameplayCue(SLGameplayTags::GameplayCue_Block, CueParams);
		return;
	}
	if (Result == ESLHitResult::Parried)
	{
		// Savuşturan hafifçe geri kayar (saldıranın geri sekmesi ReceiveParried'de)
		if (TargetChar) TargetChar->ApplyPushback(Avatar->GetActorLocation(), Feel->ParryDefenderPush);
		PlayParryFeedback(Hit);
		// Savuşturuldu: hasar yok, saldıran sendeler (ResolveHit). Anın ağırlığı için uzun donma ve sert sarsıntı.
		const float ParryStop = Step.HitStop * 2.f;
		if (Avatar) Avatar->ApplyHitStop(ParryStop);
		if (TargetChar) TargetChar->ApplyHitStop(ParryStop);
		ShakePlayerCameras(BlockCameraShake, Step.ShakeScale * 2.5f, { Avatar, TargetChar });
		TargetASC->ExecuteGameplayCue(SLGameplayTags::GameplayCue_Parry, CueParams);
		if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(Avatar))
		{
			// Parry gardı bitirdiyse büyük an, değilse kısa ve keskin
			const bool bBroke = TargetChar && TargetChar->IsPlayerControlled()
				&& UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar)->HasMatchingGameplayTag(SLGameplayTags::State_Staggered);
			if (bBroke) Moments->PlayGuardBreakMoment(TargetChar, ParryStop, FVector(Hit.ImpactPoint));
			else Moments->PlayParryMoment(Avatar, TargetChar, ParryStop, FVector(Hit.ImpactPoint));
		}
		return;
	}
	if (Result == ESLHitResult::GuardBroken)
	{
		if (TargetChar) TargetChar->ApplyPushback(Avatar->GetActorLocation(), Feel->BlockPushHeavy);
		// Gard kırıldı: hasar yok, ödül sendeleme penceresi. Tam donma ve iki kat sarsıntı.
		if (Avatar) Avatar->ApplyHitStop(Step.HitStop);
		if (TargetChar) TargetChar->ApplyHitStop(Step.HitStop);
		ShakePlayerCameras(BlockCameraShake, Step.ShakeScale * 2.f, { Avatar, TargetChar });
		// Metal çarpışması (kıvılcım) + gardın kırıldığını anlatan ağır darbe sesi üst üste
		TargetASC->ExecuteGameplayCue(SLGameplayTags::GameplayCue_Block, CueParams);
		TargetASC->ExecuteGameplayCue(SLGameplayTags::GameplayCue_GuardBreak, CueParams);
		if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(Avatar))
		{
			Moments->PlayGuardBreakMoment(Avatar, Step.HitStop, FVector(Hit.ImpactPoint));
		}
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
	if (USLCombatComponent* CombatComp = Avatar ? Avatar->FindComponentByClass<USLCombatComponent>() : nullptr)
	{
		CombatComp->PlayHitImpact(Hit, AttackType == ESLAttackType::Heavy);
	}

	// 5. Ağır vuruş: kamerada küçük bir görüş alanı itmesi
	if (AttackType == ESLAttackType::Heavy)
	{
		if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(Avatar))
		{
			Moments->PlayHeavyHitMoment(Avatar);
		}
	}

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

bool USLMeleeAttackAbility::TryGroundFinisher()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	const USLFinisherAbility* Finisher = USLFinisherAbility::FindOn(ASC);
	AActor* Victim = Finisher ? Finisher->FindGroundTarget(Avatar) : nullptr;
	if (!Victim) return false;

	// Önce bu saldırıyı kapat, sonra bitiriciyi başlat (maliyet ödenmedi)
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
	USLFinisherAbility::Trigger(ASC, Avatar, Victim);
	return true;
}

bool USLMeleeAttackAbility::TryLethalFinisher(ASLCharacterBase* Victim)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	const USLFinisherAbility* Finisher = USLFinisherAbility::FindOn(ASC);
	if (!Finisher || !Finisher->HasEntryFor(Victim->GetFinisherPose())) return false;
	if (!Finisher->RollLethalFinisher(Avatar, Victim, AttackType == ESLAttackType::Heavy)) return false;

	// Bitirici bu saldırıyı Ability.Attack üzerinden keser; başlamazsa normal vuruş devam eder
	return USLFinisherAbility::Trigger(ASC, Avatar, Victim);
}

void USLMeleeAttackAbility::UpdateWarpTarget(const FSLAttackStep& Step)
{
	const ASLCharacterBase* Avatar = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	WarpTarget = Avatar ? Avatar->FindMeleeTarget(MagnetRange, MagnetMaxAngle) : nullptr;
	WarpStopDistance = Step.WarpStopDistance;
	ApplyWarp(CVarMagnetDebug.GetValueOnGameThread() > 0);
}

void USLMeleeAttackAbility::TrackWarpTarget()
{
	const AActor* Target = WarpTarget.Get();
	const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);

	// Hedef yok ya da kaçıyor: son noktada kal (kaçış işe yarasın)
	if (!Target || (TargetASC && TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Dodging)))
	{
		GetWorld()->GetTimerManager().ClearTimer(TrackTimer);
		return;
	}
	ApplyWarp(/*bDebug*/ false);
}

void USLMeleeAttackAbility::ApplyWarp(bool bDebug) const
{
	ASLCharacterBase* Avatar = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	UMotionWarpingComponent* Warping = Avatar ? Avatar->GetMotionWarping() : nullptr;
	if (!Warping) return;

	const AActor* Target = WarpTarget.Get();
	if (!Target)
	{
		if (bDebug)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Orange,
				FString::Printf(TEXT("Miknatis: hedef yok (menzil %.0f, aci %.0f)"), MagnetRange, MagnetMaxAngle));
		}
		// Hedef yok: montajdaki warp penceresi boşa düşer, saldırı kendi kök hareketiyle oynar.
		// Oyuncu yön tuşuna basıyorsa vuruş sırasında o yöne döner (BeginInputSteer)
		Warping->RemoveWarpTarget(WarpTargetName);
		return;
	}

	FVector ToTarget = Target->GetActorLocation() - Avatar->GetActorLocation();
	ToTarget.Z = 0.f;
	const float Dist = ToTarget.Size();
	const FVector Dir = Dist > KINDA_SMALL_NUMBER ? ToTarget / Dist : Avatar->GetActorForwardVector();

	// Hedefin kılıç menzili kadar önüne: içinden geçmez, ıskalamaz.
	// Zaten daha yakınsa geri itmeyelim, yerinde dönsün. Nokta karakterin tam üstünde olursa
	// "Facing" dönüşü yön bulamaz (yüz başka yere bakar), o yüzden hedefe doğru birkaç cm ileri koy.
	constexpr float InPlaceNudge = 5.f;
	const FVector Location = Dist > WarpStopDistance
		? Target->GetActorLocation() - Dir * WarpStopDistance
		: Avatar->GetActorLocation() + Dir * InPlaceNudge;

	const FVector WarpLocation(Location.X, Location.Y, Avatar->GetActorLocation().Z);
	Warping->AddOrUpdateWarpTargetFromLocationAndRotation(WarpTargetName, WarpLocation, Dir.Rotation());

	if (bDebug)
	{
		DrawDebugSphere(Avatar->GetWorld(), Target->GetActorLocation(), 40.f, 12, FColor::Green, false, 1.5f);
		DrawDebugSphere(Avatar->GetWorld(), WarpLocation, 25.f, 12, FColor::Blue, false, 1.5f);
		DrawDebugLine(Avatar->GetWorld(), Avatar->GetActorLocation(), WarpLocation, FColor::Blue, false, 1.5f, 0, 2.f);
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Green,
			FString::Printf(TEXT("Miknatis: %s, mesafe %.0f, gidilecek %.0f"), *Target->GetName(), Dist,
				FVector::Dist2D(Avatar->GetActorLocation(), WarpLocation)));
	}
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
		const float Scaled = HitTime / FMath::Max(PlayRate, 0.1f);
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

FGameplayTag USLMeleeAttackAbility::GetWindupTag() const
{
	switch (AttackType)
	{
	case ESLAttackType::Light: return SLGameplayTags::State_Attack_Light_Windup;
	case ESLAttackType::Heavy: return SLGameplayTags::State_Attack_Heavy_Windup;
	default:                   return FGameplayTag();
	}
}

float USLMeleeAttackAbility::FindFirstHitTime(const UAnimMontage* Montage)
{
	if (!Montage) return -1.f;

	// Önce montajın kendi notify'ları
	float First = TNumericLimits<float>::Max();
	for (const FAnimNotifyEvent& Notify : Montage->Notifies)
	{
		if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>())
		{
			First = FMath::Min(First, Notify.GetTriggerTime());
		}
	}

	// Yoksa montajın içindeki animasyonlara konmuş olabilir: segment başlangıcına göre kaydır
	if (First == TNumericLimits<float>::Max())
	{
		for (const FSlotAnimationTrack& Slot : Montage->SlotAnimTracks)
		{
			for (const FAnimSegment& Segment : Slot.AnimTrack.AnimSegments)
			{
				const UAnimSequenceBase* Anim = Segment.GetAnimReference();
				if (!Anim) continue;
				for (const FAnimNotifyEvent& Notify : Anim->Notifies)
				{
					if (!Notify.NotifyStateClass || !Notify.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>()) continue;
					const float Local = Notify.GetTriggerTime();
					if (Local < Segment.AnimStartTime || Local > Segment.AnimEndTime) continue;
					const float Rate = FMath::Max(FMath::Abs(Segment.AnimPlayRate), KINDA_SMALL_NUMBER);
					First = FMath::Min(First, Segment.StartPos + (Local - Segment.AnimStartTime) / Rate);
				}
			}
		}
	}

	if (First == TNumericLimits<float>::Max()) return -1.f;
	return First / FMath::Max(Montage->RateScale, KINDA_SMALL_NUMBER);
}

void USLMeleeAttackAbility::BeginWindup(const UAnimMontage* Montage)
{
	EndWindup();

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	const FGameplayTag Tag = GetWindupTag();
	const float RawHitTime = FindFirstHitTime(Montage);
	const float HitTime = RawHitTime > 0.f ? RawHitTime / FMath::Max(PlayRate, 0.1f) : RawHitTime;
	if (!ASC || !Tag.IsValid() || HitTime <= 0.f)
	{
		if (Montage && HitTime < 0.f)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: WeaponTrace penceresi yok, hazirlik (windup) yapay zekaya gorunmez"),
				*Montage->GetName());
		}
		return;
	}

	ASC->SetLooseGameplayTagCount(Tag, 1);
	GetWorld()->GetTimerManager().SetTimer(WindupTimer, FTimerDelegate::CreateUObject(this, &USLMeleeAttackAbility::EndWindup),
		HitTime, false);

	// Kılıç inene kadar hedefi izle: hızlı tıklarken düşman yer değiştirse de vuruş ona iner
	if (WarpTarget.IsValid())
	{
		constexpr float TrackInterval = 1.f / 60.f;
		GetWorld()->GetTimerManager().SetTimer(TrackTimer,
			FTimerDelegate::CreateUObject(this, &USLMeleeAttackAbility::TrackWarpTarget), TrackInterval, true);
	}
}

void USLMeleeAttackAbility::EndWindup()
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WindupTimer);
		World->GetTimerManager().ClearTimer(TrackTimer);
	}
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->SetLooseGameplayTagCount(SLGameplayTags::State_Attack_Light_Windup, 0);
		ASC->SetLooseGameplayTagCount(SLGameplayTags::State_Attack_Heavy_Windup, 0);
	}
}

void USLMeleeAttackAbility::BeginInputSteer()
{
	StopInputSteer();
	if (WarpTarget.IsValid() || !IsPlayerOwned() || InputTurnSpeed <= 0.f) return;

	// Kilitliyken yön tuşu yana kaymak içindir: vuruş kilitli hedeften dönmesin
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	const USLLockOnComponent* Lock = Avatar ? Avatar->FindComponentByClass<USLLockOnComponent>() : nullptr;
	if (Lock && Lock->IsLockedOn()) return;

	// Dönüşü karakter kendi Tick'inde yapar (kamera kolundan önce): kamera titremez
	if (ASLPlayerCharacter* Player = Cast<ASLPlayerCharacter>(GetAvatarActorFromActorInfo()))
	{
		Player->BeginAttackSteer(InputTurnSpeed, InputTurnMaxRate);
	}
}

void USLMeleeAttackAbility::StopInputSteer()
{
	if (ASLPlayerCharacter* Player = Cast<ASLPlayerCharacter>(GetAvatarActorFromActorInfo()))
	{
		Player->EndAttackSteer();
	}
}

int32 USLMeleeAttackAbility::CountWeaponTraces(const UAnimMontage* Montage)
{
	if (!Montage) return 0;

	auto CountIn = [](const TArray<FAnimNotifyEvent>& Notifies)
	{
		int32 Count = 0;
		for (const FAnimNotifyEvent& Notify : Notifies)
		{
			Count += Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>();
		}
		return Count;
	};

	// Önce montajın kendi notify'ları, yoksa içindeki animasyonlarınki (FindFirstHitTime ile aynı sıra)
	int32 Count = CountIn(Montage->Notifies);
	if (Count > 0) return Count;
	for (const FSlotAnimationTrack& Slot : Montage->SlotAnimTracks)
	{
		for (const FAnimSegment& Segment : Slot.AnimTrack.AnimSegments)
		{
			if (const UAnimSequenceBase* Anim = Segment.GetAnimReference())
			{
				Count += CountIn(Anim->Notifies);
			}
		}
	}
	return Count;
}

void USLMeleeAttackAbility::OpenCancelWindow()
{
	// Çok vuruşlu hamle (özel hamle): son kesik bitmeden pencere açılmaz, yoksa tık spamı hamleyi yarıda keser
	++TracesEnded;
	if (!OpensCancelWindowEarly() && TracesEnded < TracesInStep) return;

	// Kılıç çekildi: dönüş biter (sonraki adım yeniden başlatır)
	StopInputSteer();
	if (bCancelWindowOpen) return;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->AddLooseGameplayTag(SLGameplayTags::State_Window_Cancel);
		bCancelWindowOpen = true;
		CancelWindowOpenTime = GetWorld()->GetTimeSeconds();
	}

	// Vuruş sırasında tıklandıysa sonraki adım hemen. Montaj notify'ının içindeyiz: bir sonraki karede başlat.
	if (bNextQueued && IsPlayerOwned())
	{
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (IsActive()) TryAdvanceCombo();
		}));
	}
}

void USLMeleeAttackAbility::CloseCancelWindow()
{
	if (!bCancelWindowOpen) return;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(SLGameplayTags::State_Window_Cancel);
	}
	bCancelWindowOpen = false;
}

void USLMeleeAttackAbility::PlayParryFeedback(const FHitResult& Hit) const
{
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	const FVector Location = Hit.ImpactPoint.IsNearlyZero() ? FVector(Hit.Location) : FVector(Hit.ImpactPoint);

	if (UNiagaraSystem* Spark = Feel->ParrySpark.LoadSynchronous())
	{
		const FRotator Rotation = Hit.ImpactNormal.IsNearlyZero() ? FRotator::ZeroRotator : Hit.ImpactNormal.Rotation();
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Spark, Location, Rotation, FVector(Feel->ParrySparkScale));
	}
	if (USoundBase* Sound = Feel->ParrySound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, 1.f, Feel->ParrySoundPitch);
	}
}
