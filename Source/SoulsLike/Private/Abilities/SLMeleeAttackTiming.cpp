// Zamanlama: hazırlık (windup), iptal penceresi, vuruş sırasında dönüş, kırmızıdan kaçış.
// SLMeleeAttackAbility sınıfının parçası; çekirdek SLMeleeAttackAbility.cpp'de.

#include "Abilities/SLMeleeAttackAbility.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "Characters/SLCharacterBase.h"
#include "Characters/SLPlayerCharacter.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLLockOnComponent.h"
#include "Kismet/GameplayStatics.h"
#include "SLGameplayTags.h"
#include "SoulsLike.h"
#include "TimerManager.h"

bool USLMeleeAttackAbility::CanMoveCancel() const
{
	return IsActive() && bCancelWindowOpen && !bNextQueued
		&& GetWorld()->GetTimeSeconds() - CancelWindowOpenTime >= MoveCancelDelay;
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
	const float HitTime = RawHitTime > 0.f ? RawHitTime / FMath::Max(EffectivePlayRate(), 0.1f) : RawHitTime;
	if (!ASC || !Tag.IsValid() || HitTime <= 0.f)
	{
		if (Montage && HitTime < 0.f)
		{
			UE_LOG(LogSoulsLike, Warning, TEXT("%s: WeaponTrace penceresi yok, hazirlik (windup) yapay zekaya gorunmez"),
				*Montage->GetName());
		}
		return;
	}

	ASC->SetLooseGameplayTagCount(Tag, 1);
	GetWorld()->GetTimerManager().SetTimer(WindupTimer, FTimerDelegate::CreateUObject(this, &USLMeleeAttackAbility::OnWindupElapsed),
		HitTime, false);

	// Kılıç inene kadar hedefi izle: hızlı tıklarken düşman yer değiştirse de vuruş ona iner
	if (WarpTarget.IsValid())
	{
		constexpr float TrackInterval = 1.f / 60.f;
		GetWorld()->GetTimerManager().SetTimer(TrackTimer,
			FTimerDelegate::CreateUObject(this, &USLMeleeAttackAbility::TrackWarpTarget), TrackInterval, true);
	}
}

bool USLMeleeAttackAbility::KeepsTrackingAfterWindup(bool bPlayerOwned, int32 TracesInStep)
{
	return !bPlayerOwned && TracesInStep > 1;
}

void USLMeleeAttackAbility::OnWindupElapsed()
{
	// Çok vuruşlu AI hamlesi: hedef izlemesi son kesik bitene kadar sürer (OpenCancelWindow durdurur)
	const bool bKeepTracking = KeepsTrackingAfterWindup(IsPlayerOwned(), TracesInStep);
	FTimerHandle KeptTrack = TrackTimer;
	if (bKeepTracking) TrackTimer.Invalidate();
	EndWindup();
	if (bKeepTracking) TrackTimer = KeptTrack;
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

bool USLMeleeAttackAbility::IsRedNearMiss(bool bRed, bool bTargetHit, bool bTargetDodged, float DistanceCm, float RangeCm)
{
	return bRed && !bTargetHit && bTargetDodged && DistanceCm <= RangeCm;
}

void USLMeleeAttackAbility::CheckRedNearMiss()
{
	if (IsPlayerOwned()) return;
	ASLCharacterBase* Avatar = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	ASLPlayerCharacter* Player = Cast<ASLPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const USLCombatComponent* Combat = Avatar ? Avatar->FindComponentByClass<USLCombatComponent>() : nullptr;
	if (!Player || !Combat || Player->IsDead()) return;

	constexpr float DodgeGrace = 0.15f;   // pencere açılmadan hemen önce biten kaçış da sayılır
	const bool bNearMiss = IsRedNearMiss(GetCurrentHitColor() == ESLAttackColor::Red, Combat->HasHitThisWindow(Player),
		Player->DodgedSince(Combat->GetTraceBeginTime() - DodgeGrace),
		FVector::Dist2D(Player->GetActorLocation(), Avatar->GetActorLocation()),
		GetDefault<USLCombatFeelSettings>()->RedNearMissRange);
	if (bNearMiss) Player->OnAttackEvaded(Avatar);
}

void USLMeleeAttackAbility::OpenCancelWindow()
{
	CheckRedNearMiss();
	if (!IsActive()) return;   // kaçış saldırıyı kesti

	// Çok vuruşlu hamle (özel hamle): son kesik bitmeden pencere açılmaz, yoksa tık spamı hamleyi yarıda keser
	++TracesEnded;
	if (TracesEnded >= TracesInStep) GetWorld()->GetTimerManager().ClearTimer(TrackTimer);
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
