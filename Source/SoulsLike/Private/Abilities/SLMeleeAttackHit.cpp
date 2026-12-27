// İsabet: sonuç (isabet, blok, parry, gard kırma) ve her birinin hissi, bitiriciye dönüşme.
// SLMeleeAttackAbility sınıfının parçası; çekirdek SLMeleeAttackAbility.cpp'de.

#include "Abilities/SLMeleeAttackAbility.h"

#include "Abilities/SLFinisherAbility.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Camera/CameraShakeBase.h"
#include "Characters/SLCharacterBase.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLMovementHelpers.h"
#include "Characters/SLPlayerCharacter.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLHitPolish.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "SLGameplayTags.h"
#include "Sound/SoundBase.h"

struct USLMeleeAttackAbility::FHitContext
{
	ASLCharacterBase& Attacker;
	ASLCharacterBase* Victim;          // null: karakter olmayan hedef (kukla)
	UAbilitySystemComponent& VictimASC;
	const FHitResult& Hit;
	const FSLAttackStep& Step;
	const USLCombatFeelSettings& Feel;
	FGameplayCueParameters Cue;
	float Damage = 0.f;
	bool bStunBonus = false;           // Sha Chi'si kırılmış hedefe oyuncu vuruşu

	// Bloklanan, savuşturulan ve gard kıran vuruşta ikisi de aynı süre donar
	void FreezeBoth(float Duration) const
	{
		Attacker.ApplyHitStop(Duration);
		if (Victim) Victim->ApplyHitStop(Duration);
	}

	void PushVictim(float Distance) const
	{
		if (Victim) Victim->ApplyPushback(Attacker.GetActorLocation(), Distance);
	}
};

void USLMeleeAttackAbility::OnWeaponHit(AActor* Target, const FHitResult& Hit)
{
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	ASLCharacterBase* Attacker = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	if (!TargetASC || !Attacker || !DamageEffect) return;
	ASLCharacterBase* Victim = Cast<ASLCharacterBase>(Target);

	if (TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Invulnerable) ||
		TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Dead))
	{
		// Atılmanın dokunulmazlığına denk geldi: tam zamanında kaçış
		if (Victim && TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Dodging)) Victim->OnAttackEvaded(Attacker);
		return;
	}
	if (!GetActiveSteps().IsValidIndex(ComboIndex)) return;
	if (Victim) bHadContact = true;

	const USLCombatFeelSettings& Feel = *GetDefault<USLCombatFeelSettings>();
	FHitContext Context{ *Attacker, Victim, *TargetASC, Hit, GetActiveSteps()[ComboIndex], Feel };
	Context.Cue.Location = Hit.ImpactPoint;
	Context.Cue.Normal = Hit.ImpactNormal;
	Context.Cue.Instigator = Attacker;
	// Sha Chi kırılma ödülü: sersemleyen düşmana oyuncunun vuruşu kat kat
	const bool bVictimExhausted = Victim && Victim->IsExhausted();
	Context.bStunBonus = Attacker->IsPlayerControlled() && bVictimExhausted;
	Context.Damage = SLHitPolish::StunnedDamage(Context.Step.Damage, Attacker->IsPlayerControlled(), bVictimExhausted,
		Feel.StunnedDamageMultiplier);

	// Öldürücü vuruş bitiriciye dönüşür (bloklanan vuruş hasar vermez, öldüremez)
	if (Victim && !IsBlockedForLethal(bUnblockable, Victim->IsBlockingAgainst(Attacker))
		&& Victim->GetHealthFloor() <= 0.f && Context.Damage >= Victim->GetHealth() && TryLethalFinisher(Victim))
	{
		return;
	}

	// Sonuca vurulan taraf karar verir (blok, parry, gard kırılması)
	const ESLHitResult Result = Victim ? Victim->ResolveHit(Attacker, AttackType, bUnblockable, GetCurrentHitColor())
		: ESLHitResult::Hit;
	GrantHitFocus(Context, Result);
	switch (Result)
	{
	case ESLHitResult::Blocked:     OnHitBlocked(Context); break;
	case ESLHitResult::Parried:     OnHitParried(Context); break;
	case ESLHitResult::GuardBroken: OnHitBrokeGuard(Context); break;
	default:                        OnHitLanded(Context, Result); break;
	}
}

void USLMeleeAttackAbility::GrantHitFocus(const FHitContext& Context, ESLHitResult Result) const
{
	// Savunan (oyuncu) parry ile, saldıran isabetle kazanır
	if (Result == ESLHitResult::Parried && Context.Victim) Context.Victim->AddFocus(Context.Feel.FocusPerParry);
	if (!GrantsFocus()) return;

	switch (Result)
	{
	case ESLHitResult::Hit:
	case ESLHitResult::Knockdown:
		Context.Attacker.AddFocus(AttackType == ESLAttackType::Heavy ? Context.Feel.FocusPerHeavyHit : Context.Feel.FocusPerLightHit);
		break;
	case ESLHitResult::Blocked:     Context.Attacker.AddFocus(Context.Feel.FocusPerBlockedHit); break;
	case ESLHitResult::GuardBroken: Context.Attacker.AddFocus(Context.Feel.FocusPerGuardBreak); break;
	default: break;
	}
}

void USLMeleeAttackAbility::OnHitBlocked(const FHitContext& Context)
{
	// Savunan geri kayar: saldıran ileri, savunan geri; temas korunur
	const float PushScale = Context.Victim && Context.Victim->IsA<ASLPlayerCharacter>() ? Context.Feel.PlayerBlockPushScale : 1.f;
	Context.PushVictim((AttackType == ESLAttackType::Heavy ? Context.Feel.BlockPushHeavy : Context.Feel.BlockPushLight) * PushScale);

	// Hasar yok: kısa donma, sert metal sarsıntısı, kıvılcım
	Context.FreezeBoth(Context.Step.HitStop * BlockHitStopScale);
	ShakePlayerCameras(BlockCameraShake, Context.Step.ShakeScale, { &Context.Attacker, Context.Victim });
	Context.VictimASC.ExecuteGameplayCue(SLGameplayTags::GameplayCue_Block, Context.Cue);
	PlayBlockFeedback(Context.Hit);
	PlayHeavyGround(Context.Victim);
}

void USLMeleeAttackAbility::OnHitParried(const FHitContext& Context)
{
	// Savuşturan hafifçe geri kayar (saldıranın geri sekmesi ReceiveParried'de)
	Context.PushVictim(Context.Feel.ParryDefenderPush);
	PlayParryFeedback(Context.Hit);
	PlayHeavyGround(Context.Victim);

	// Hasar yok, saldıran sendeler (ResolveHit). Anın ağırlığı için uzun donma ve sert sarsıntı.
	const float ParryStop = Context.Step.HitStop * 2.f;
	Context.FreezeBoth(ParryStop);
	ShakePlayerCameras(BlockCameraShake, Context.Step.ShakeScale * 2.5f, { &Context.Attacker, Context.Victim });
	SLHitPolish::PlayRumble(Context.Victim, ESLRumble::Parry);
	SLHitPolish::PlayRumble(&Context.Attacker, ESLRumble::Parry);
	Context.VictimASC.ExecuteGameplayCue(SLGameplayTags::GameplayCue_Parry, Context.Cue);

	if (bGrantsParryCounter && Context.Victim)
	{
		// Savuşturan havadan kesik atar (USLParryCounterAbility)
		FGameplayEventData Payload;
		Payload.Instigator = &Context.Attacker;
		Payload.Target = &Context.Attacker;
		UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Context.Victim, SLGameplayTags::Event_ParryCounter, Payload);
	}

	USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(&Context.Attacker);
	if (!Moments) return;
	// Parry gardı bitirdiyse büyük an, değilse kısa ve keskin
	const bool bBroke = Context.Victim && Context.Victim->IsPlayerControlled()
		&& GetAbilitySystemComponentFromActorInfo()->HasMatchingGameplayTag(SLGameplayTags::State_Staggered);
	if (bBroke) Moments->PlayGuardBreakMoment(Context.Victim, ParryStop, FVector(Context.Hit.ImpactPoint));
	else Moments->PlayParryMoment(&Context.Attacker, Context.Victim, ParryStop);
}

void USLMeleeAttackAbility::OnHitBrokeGuard(const FHitContext& Context)
{
	// Gard kırıldı: hasar yok, ödül sendeleme penceresi. Tam donma ve iki kat sarsıntı.
	Context.PushVictim(Context.Feel.BlockPushHeavy);
	Context.FreezeBoth(Context.Step.HitStop);
	ShakePlayerCameras(BlockCameraShake, Context.Step.ShakeScale * 2.f, { &Context.Attacker, Context.Victim });

	// Metal çarpışması (kıvılcım) + gardın kırıldığını anlatan ağır darbe sesi üst üste
	Context.VictimASC.ExecuteGameplayCue(SLGameplayTags::GameplayCue_Block, Context.Cue);
	Context.VictimASC.ExecuteGameplayCue(SLGameplayTags::GameplayCue_GuardBreak, Context.Cue);
	PlayBlockFeedback(Context.Hit);
	PlayHeavyGround(Context.Victim);
	if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(&Context.Attacker))
	{
		Moments->PlayGuardBreakMoment(&Context.Attacker, Context.Step.HitStop, FVector(Context.Hit.ImpactPoint));
	}
}

void USLMeleeAttackAbility::OnHitLanded(const FHitContext& Context, ESLHitResult Result)
{
	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(DamageEffect);
	Spec.Data->SetSetByCallerMagnitude(SLGameplayTags::Data_Damage, Context.Damage);
	GetAbilitySystemComponentFromActorInfo()->ApplyGameplayEffectSpecToTarget(*Spec.Data, &Context.VictimASC);

	// Oyuncunun hafif zincirini kapatan vuruş ve sersemleyene vuruş daha ağır (uzun donma, sert sarsıntı)
	const bool bCloser = Context.bStunBonus
		|| SLHitPolish::IsComboCloser(Context.Attacker.IsPlayerControlled(), AttackType, IsOnLastStep(), GetActiveSteps().Num());
	const bool bHeavyFeel = AttackType == ESLAttackType::Heavy || bCloser;

	const float HitStop = Context.Step.HitStop * (bCloser ? Context.Feel.CloserHitStopScale : 1.f);
	Context.Attacker.ApplyHitStop(HitStop);
	// Skil yapan zırhlı boss donmaz: hazırlığının zamanlaması (parry ritmi) bozulmasın
	if (Context.Victim && !Context.Victim->IsArmoredMidAttack()) Context.Victim->ApplyHitStop(HitStop);

	ShakePlayerCameras(Context.Step.CameraShake, Context.Step.ShakeScale * (bCloser ? Context.Feel.CloserShakeScale : 1.f),
		{ &Context.Attacker, Context.Victim });
	SLHitPolish::PlayRumble(&Context.Attacker, bHeavyFeel ? ESLRumble::HeavyHit : ESLRumble::LightHit);
	SLHitPolish::PlayRumble(Context.Victim, ESLRumble::TookHit);

	PlayLandedFeedback(Context, Result);
	PushLandedVictim(Context);

	// Ağır vuruş ve kombo kapanışı: kamerada küçük bir görüş alanı itmesi
	if (bHeavyFeel)
	{
		if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(&Context.Attacker)) Moments->PlayHeavyHitMoment(&Context.Attacker);
	}
}

void USLMeleeAttackAbility::PlayLandedFeedback(const FHitContext& Context, ESLHitResult Result) const
{
	// Ses ve kıvılcım: GCN_Hit çarpma noktasında çalışır
	Context.VictimASC.ExecuteGameplayCue(SLGameplayTags::GameplayCue_Hit, Context.Cue);
	const bool bVictimIsPlayer = Context.Victim && Context.Victim->IsPlayerControlled();
	const USLCombatComponent* AttackerCombat = Context.Attacker.FindComponentByClass<USLCombatComponent>();
	if (AttackerCombat && SLHitPolish::PlaysImpactSparks(Result, bVictimIsPlayer))
	{
		AttackerCombat->PlayHitImpact(Context.Hit, AttackType == ESLAttackType::Heavy);
	}
	PlayHeavyGround(Context.Victim);

	// Et: vurulan bir an parlar, çarpma noktasında kan ve kesik sesi (metal vuruş sesinin üstüne)
	if (!Context.Victim || !SLHitPolish::IsFleshHit(Result)) return;
	if (USLCombatComponent* VictimCombat = Context.Victim->FindComponentByClass<USLCombatComponent>())
	{
		VictimCombat->PlayHitFlash(SLHitPolish::HitFlashColor(AttackType, bVictimIsPlayer, &Context.Feel));
		VictimCombat->PlayFleshImpact(Context.Hit);
	}
}

void USLMeleeAttackAbility::PushLandedVictim(const FHitContext& Context) const
{
	// Düşman vuruşun tersine kayar (oyuncu kendi tepkisiyle geri gider).
	// Skil yapan zırhlı boss itilmez: hedeflediği yer ve hazırlığı bozulmasın
	if (!Context.Victim || Context.Victim->IsA<ASLPlayerCharacter>() || Context.Victim->IsDead()
		|| Context.Victim->IsArmoredMidAttack()) return;

	const bool bStaggered = Context.VictimASC.HasMatchingGameplayTag(SLGameplayTags::State_Staggered);
	const float Push = ASLCharacterBase::HitKnockback(AttackType, bStaggered, &Context.Feel);
	if (Push > 0.f) Context.PushVictim(Push);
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

bool USLMeleeAttackAbility::TryOpeningFinisher()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	const USLFinisherAbility* Finisher = USLFinisherAbility::FindOn(ASC);
	if (!Finisher) return false;
	AActor* Victim = Finisher->FindGroundTarget(Avatar);
	if (!Victim) Victim = Finisher->FindExecutionTarget(Avatar);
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

void USLMeleeAttackAbility::PlayParryFeedback(const FHitResult& Hit)
{
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	const FVector Location = SLFeedbackFX::ImpactLocation(Hit);

	const FRotator Rotation = Hit.ImpactNormal.IsNearlyZero() ? FRotator::ZeroRotator : Hit.ImpactNormal.Rotation();
	SLFeedbackFX::SpawnAt(this, SLFeedbackFX::LoadKept(Feel->ParrySpark), Location, Rotation, Feel->ParrySparkScale);
	SLFeedbackFX::SpawnAt(this, SLFeedbackFX::LoadKept(Feel->ParryRingEffect), Location, Rotation, Feel->ParryRingScale);
	if (USoundBase* Clang = SLFeedbackFX::LoadNoRepeat(Feel->ParryClangSounds, LastParryClang))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Clang, Location, Feel->ClangVolume);
	}
	if (USoundBase* Sound = SLFeedbackFX::LoadKept(Feel->ParrySound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, 1.f, Feel->ParrySoundPitch);
	}
}

void USLMeleeAttackAbility::PlayBlockFeedback(const FHitResult& Hit)
{
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	const FVector Location = SLFeedbackFX::ImpactLocation(Hit);
	if (USoundBase* Clang = SLFeedbackFX::LoadNoRepeat(Feel->BlockClangSounds, LastBlockClang))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Clang, Location, Feel->ClangVolume);
	}
}

void USLMeleeAttackAbility::PlayHeavyGround(const ASLCharacterBase* Defender) const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	const ASLEnemyCharacter* Enemy = Cast<ASLEnemyCharacter>(Avatar);
	const bool bPlayer = Avatar && Avatar->IsA<ASLPlayerCharacter>();
	if (!Defender || !SLFeedbackFX::ShouldPlayHeavyGround(Enemy && Enemy->IsBoss(), bPlayer, AttackType)) return;

	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	SLFeedbackFX::SpawnAt(this, SLFeedbackFX::LoadKept(Feel->BossHeavyGroundEffect), SLMovement::FeetLocation(*Defender),
		Defender->GetActorRotation(), Feel->BossHeavyGroundScale);
}

ESLAttackColor USLMeleeAttackAbility::HitColor(ESLAttackColor Effective, bool bLastStep, int32 TraceIndex, int32 TracesInStep)
{
	return bLastStep && TraceIndex == FMath::Max(TracesInStep, 1) - 1 ? Effective : ESLAttackColor::None;
}

ESLAttackColor USLMeleeAttackAbility::GetCurrentHitColor() const
{
	// Açık pencerenin sırası = şimdiye dek kapanan pencere sayısı
	return HitColor(GetEffectiveColor(), IsOnLastStep(), TracesEnded, TracesInStep);
}

bool USLMeleeAttackAbility::IsBlockedForLethal(bool bUnblockable, bool bTargetBlocking)
{
	return !bUnblockable && bTargetBlocking;
}
