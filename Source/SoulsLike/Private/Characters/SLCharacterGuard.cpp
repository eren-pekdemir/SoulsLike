// Sha Chi: harcanması, yenilenmesi, kırılınca tükenme ve sendeleme penceresi.
// SLCharacterBase sınıfının parçası; çekirdek SLCharacterBase.cpp'de.

#include "Characters/SLCharacterBase.h"

#include "Abilities/SLAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Combat/SLCombatTypes.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLHitPolish.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "SLGameplayTags.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

void ASLCharacterBase::BreakGuard(AActor* Attacker)
{
	// Sha Chi barlı: tükenir, gard dolana kadar sendeler
	if (bUseGuardBar)
	{
		BeginExhaustion(Attacker);
		return;
	}
	BeginStaggerWindow();
	SendEventToSelf(SLGameplayTags::Event_Stagger, Attacker);
}

float ASLCharacterBase::ExhaustRefillPerSecond(float MaxGuard, float RefillTime)
{
	constexpr float MinRefillTime = 0.1f;
	return MaxGuard / FMath::Max(RefillTime, MinRefillTime);
}

void ASLCharacterBase::BeginExhaustion(AActor* Source)
{
	bExhausted = true;
	GetWorldTimerManager().ClearTimer(StaggerTimer);   // kısa sendeleme bitince tükenmeyi kaldırmasın
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), 0.f);
	AbilitySystem->SetLooseGameplayTagCount(SLGameplayTags::State_Staggered, 1);
	GetWorldTimerManager().SetTimer(ExhaustTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		AdvanceExhaustion(GuardRegenInterval);
	}), GuardRegenInterval, true);
	SendEventToSelf(SLGameplayTags::Event_Stagger, Source);
	PlayBreakMoment(Source);
}

void ASLCharacterBase::EndExhaustion()
{
	if (!bExhausted) return;
	GetWorldTimerManager().ClearTimer(StaggerTimer);
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), Attributes->GetMaxGuard());
	StopExhaustion();
}

void ASLCharacterBase::StopExhaustion()
{
	bExhausted = false;
	GetWorldTimerManager().ClearTimer(ExhaustTimer);
	AbilitySystem->SetLooseGameplayTagCount(SLGameplayTags::State_Staggered, 0);
}

void ASLCharacterBase::PlayBreakMoment(AActor* Source)
{
	// Kırılmayı oyuncu yaptıysa: ağır çekim + beyaz flaş + kamera itmesi (oyuncu değilse an sessizce atlanır)
	const FVector Chest = GetActorLocation() + FVector(0.f, 0.f, 60.f);
	if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(this))
	{
		Moments->PlayGuardBreakMoment(Source, /*HitStopDuration*/ 0.05f, Chest);
	}
	if (USoundBase* Break = SLFeedbackFX::LoadKept(GetDefault<USLCombatFeelSettings>()->ShaChiBreakSound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Break, Chest);
	}
	Combat->PlayVoice(ESLVoice::Pain, /*bForce*/ true);
	SLHitPolish::PlayRumble(Source, ESLRumble::Parry);
	// Sendeleme tepkisinin yerine uzun sersemleme (aynı yuvada onu keser)
	if (ExhaustMontage && GetMesh() && GetMesh()->GetAnimInstance()) PlayAnimMontage(ExhaustMontage);
}

void ASLCharacterBase::AdvanceExhaustion(float DeltaSeconds)
{
	if (!bExhausted) return;
	if (IsDead())
	{
		StopExhaustion();
		return;
	}

	const float MaxGuard = Attributes->GetMaxGuard();
	const float Rate = ExhaustRefillPerSecond(MaxGuard, GetDefault<USLCombatFeelSettings>()->ShaChiExhaustRefillTime);
	const float Guard = FMath::Min(Attributes->GetGuard() + Rate * DeltaSeconds, MaxGuard);
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), Guard);

	if (Guard >= MaxGuard)
	{
		StopExhaustion();
		OnExhaustionRecovered();
		return;
	}
	// Yere düşürüldüyse yatma kendi durumunu yönetir; kalkınca yine sendeler
	if (!AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Down))
	{
		AbilitySystem->SetLooseGameplayTagCount(SLGameplayTags::State_Staggered, 1);
	}
}

void ASLCharacterBase::BeginStaggerWindow(float Duration)
{
	// Sendelemeye yeni giriyorsa inler (tekrar açılan pencerede değil)
	if (!AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Staggered)) Combat->PlayVoice(ESLVoice::Pain, /*bForce*/ true);
	// Sayaç değil sabit 1: pencere tekrar açılırsa süre baştan başlar, tag birikmez
	AbilitySystem->SetLooseGameplayTagCount(SLGameplayTags::State_Staggered, 1);
	GetWorldTimerManager().SetTimer(StaggerTimer, this, &ASLCharacterBase::EndStaggerWindow,
		Duration > 0.f ? Duration : StaggerDuration, false);
}

void ASLCharacterBase::ClearStaggerAndExhaustion()
{
	EndExhaustion();
	GetWorldTimerManager().ClearTimer(StaggerTimer);
	AbilitySystem->SetLooseGameplayTagCount(SLGameplayTags::State_Staggered, 0);
}

void ASLCharacterBase::EndStaggerWindow()
{
	GetWorldTimerManager().ClearTimer(StaggerTimer);
	// Tükenmişken kısa pencere bitse de sendeleme Sha Chi dolana kadar sürer (yerdeyken değil)
	const bool bKeepStaggered = bExhausted && !AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Down);
	AbilitySystem->SetLooseGameplayTagCount(SLGameplayTags::State_Staggered, bKeepStaggered ? 1 : 0);
}

bool ASLCharacterBase::RegeneratesGuard() const
{
	return bUseGuardBar && bGuardRegenerates && GuardRegenRate > 0.f;
}

bool ASLCharacterBase::DrainGuard(float Amount, AActor* Source)
{
	// Tükenmişken erimez: dolum sürer
	if (!bUseGuardBar || bExhausted || IsDead() || Amount <= 0.f) return false;
	AbilitySystem->ApplyModToAttribute(USLAttributeSet::GetGuardAttribute(), EGameplayModOp::Additive, -Amount);
	LastGuardHitTime = GetWorld()->GetTimeSeconds();
	if (Attributes->GetGuard() > 0.f) return false;
	BreakGuard(Source);
	return true;
}

void ASLCharacterBase::TickGuardRegen()
{
	if (IsDead())
	{
		GetWorldTimerManager().ClearTimer(GuardRegenTimer);
		return;
	}

	if (GetWorld()->GetTimeSeconds() - LastGuardHitTime < GuardRegenDelay) return;
	if (Attributes->GetGuard() >= Attributes->GetMaxGuard()) return;

	// Base değere ekler; PreAttributeBaseChange MaxGuard'a sıkıştırır
	AbilitySystem->ApplyModToAttribute(USLAttributeSet::GetGuardAttribute(), EGameplayModOp::Additive,
		GuardRegenRate * GuardRegenInterval);
}
