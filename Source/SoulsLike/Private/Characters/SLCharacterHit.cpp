// Vuruş alma: blok/parry/isabet kararı, hasar tepkisi ve geri itilme kuralları.
// SLCharacterBase sınıfının parçası; çekirdek SLCharacterBase.cpp'de.

#include "Characters/SLCharacterBase.h"

#include "Abilities/SLAbilityQuery.h"
#include "Abilities/SLAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLCombatTypes.h"
#include "Combat/SLHitDirection.h"
#include "SLGameplayTags.h"
#include "TimerManager.h"

void ASLCharacterBase::HandleDamage(float Damage, AActor* DamageInstigator)
{
	if (Attributes->GetHealth() <= 0.0f)
	{
		if (!IsDead()) Die(DamageInstigator);
		return;   // ölen karaktere sarsılma event'i gitmesin
	}

	Combat->PlayVoice(ESLVoice::Pain);

	// İnfaz ediliyor: tepkiyi eşli montaj oynuyor, sendeleme onu kesmesin
	if (AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_BeingExecuted)) return;

	// Sendeleyen (tükenmiş) karakter her vuruşta sendeleme tepkisini tekrar oynar: vurduğun hissedilsin.
	// Sendeleme süresi bozulmaz (etiket zamanlayıcıyla yönetilir). Yerde yatan tepki vermez.
	const ESLHitReaction Reaction = PickHitReaction(AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Staggered),
		AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Down), HasHyperArmor());
	if (Reaction == ESLHitReaction::StaggerReplay)
	{
		SendEventToSelf(SLGameplayTags::Event_Stagger, DamageInstigator);
		return;
	}
	if (Reaction == ESLHitReaction::None) return;

	// GA_HitReact bu event'le kendiliğinden başlar (yeteneğin trigger'ı)
	FGameplayEventData Payload;
	Payload.Instigator = DamageInstigator;
	Payload.EventMagnitude = Damage;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(this, SLGameplayTags::Event_HitReact, Payload);
}

ESLHitResult ASLCharacterBase::ResolveHit(AActor* Attacker, ESLAttackType Type, bool bUnblockable, ESLAttackColor Color)
{
	// Sendeleyene ağır vuruş: yere düşer. Hasar yine normal uygulanır.
	if (Type == ESLAttackType::Heavy && CanBeKnockedDown() && AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Staggered))
	{
		// Yerde yatma kendi State.Down'ını verir. Tükenme sürer: kalkınca gard dolmadıysa yine sendeler
		GetWorldTimerManager().ClearTimer(StaggerTimer);
		AbilitySystem->SetLooseGameplayTagCount(SLGameplayTags::State_Staggered, 0);
		SendEventToSelf(SLGameplayTags::Event_Knockdown, Attacker);
		return ESLHitResult::Knockdown;
	}

	// Bloklanamaz saldırı (kırmızı): ne parry ne blok, düz isabet
	if (bUnblockable)
	{
		ChipGuardOnHit(Attacker, Type);
		return ESLHitResult::Hit;
	}

	// Kırmızı: parry tutmaz; bloklayanın gardı kırılır
	if (Color == ESLAttackColor::Red)
	{
		if (!IsBlockingAgainst(Attacker))
		{
			ChipGuardOnHit(Attacker, Type);
			return ESLHitResult::Hit;
		}
		// Oyuncu (gard barı yok) Sha Chi'li saldıranın kırmızısını tuttu: blok sağlam, saldıran sendeler
		ASLCharacterBase* RedAttacker = Cast<ASLCharacterBase>(Attacker);
		if (!bUseGuardBar && RedAttacker && RedAttacker->UsesGuardBar())
		{
			SendEventToSelf(SLGameplayTags::Event_Blocked, Attacker);
			RedAttacker->ReceiveRedBlocked(this);
			return ESLHitResult::Blocked;
		}
		BreakGuard(Attacker);
		return ESLHitResult::GuardBroken;
	}

	// Parry: oyuncunun zamanlı parry'si kırmızı dışında her vuruşu (ağır da) tutar (State.Parrying).
	// Düşman bloklarken ParryChance ile savuşturur; o şans renksiz ağır vuruşu tutmaz.
	if (SLCombat::GetHitDirection(this, Attacker) == ESLHitDirection::Front)
	{
		const bool bTimedParry = AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Parrying);
		const bool bChanceParryable = Color == ESLAttackColor::Blue || Type != ESLAttackType::Heavy;
		const bool bChanceParry = bChanceParryable && ParryChance > 0.f && IsBlockingAgainst(Attacker) && FMath::FRand() < ParryChance;
		if (bTimedParry || bChanceParry)
		{
			SendEventToSelf(SLGameplayTags::Event_ParrySuccess, Attacker);
			if (ASLCharacterBase* AttackerChar = Cast<ASLCharacterBase>(Attacker))
			{
				AttackerChar->ReceiveParried(this, Color);
			}
			return ESLHitResult::Parried;
		}
	}

	if (!IsBlockingAgainst(Attacker))
	{
		ChipGuardOnHit(Attacker, Type);
		return ESLHitResult::Hit;
	}
	
	const float Remaining = SpendBlockResource(Type);
	// Gard barı olmayan (oyuncu): renksiz/mavi vuruş bloku hiç kırmaz, yalnızca geri iter
	if (Remaining <= 0.f && bUseGuardBar)
	{
		BreakGuard(Attacker);
		return ESLHitResult::GuardBroken;
	}

	SendEventToSelf(SLGameplayTags::Event_Blocked, Attacker);

	// PBZ: oyuncunun bloğu da saldıranın gardını (Sha-Chi) eritir; biterse saldıran sendeler
	ASLCharacterBase* AttackerChar = Cast<ASLCharacterBase>(Attacker);
	if (!bUseGuardBar && AttackerChar && AttackerChar->UsesGuardBar())
	{
		const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
		AttackerChar->DrainGuard(Type == ESLAttackType::Heavy ? Feel->BlockGuardDamageHeavy : Feel->BlockGuardDamageLight, this);
	}
	return ESLHitResult::Blocked;
}

void ASLCharacterBase::ApplyDirectDamage(float Damage, AActor* DamageInstigator)
{
	if (Damage <= 0.f || IsDead()) return;
	const float Health = AbilitySystem->GetNumericAttribute(USLAttributeSet::GetHealthAttribute());
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetHealthAttribute(), FMath::Max(Health - Damage, FMath::Min(GetHealthFloor(), Health)));
	HandleDamage(Damage, DamageInstigator);
}

bool ASLCharacterBase::ReceiveParried(AActor* Parrier, ESLAttackColor Color)
{
	if (IsDead()) return false;

	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	if (Parrier) ApplyPushback(Parrier->GetActorLocation(), Feel->ParryRecoilPush);

	// Oyuncu savuşturuldu: kısa sendeleme (kendi StaggerDuration'ı)
	if (!bUseGuardBar)
	{
		BeginStaggerWindow();
		SendEventToSelf(SLGameplayTags::Event_Stagger, Parrier);
		return false;
	}

	// Düşman: saldırısı kesilir, gardı (Sha-Chi) erir
	const FGameplayTagContainer AttackTags(SLGameplayTags::Ability_Attack);
	AbilitySystem->CancelAbilities(&AttackTags);

	// Mavi saldırı savuşturuldu: kısa ceza sendelemesi (vurma fırsatı); Sha Chi çok erir, 0'da tükenir
	if (Color == ESLAttackColor::Blue)
	{
		if (DrainGuard(Feel->BlueParryGuardDamage, Parrier)) return true;
		BeginStaggerWindow();
		SendEventToSelf(SLGameplayTags::Event_Stagger, Parrier);
		return true;
	}

	if (DrainGuard(Feel->ParryGuardDamage, Parrier)) return true;

	// Kısa geri sekme: vurulma tepkisi (yönü savuşturana göre)
	SendEventToSelf(SLGameplayTags::Event_HitReact, Parrier);
	return false;
}

float ASLCharacterBase::SpendBlockResource(ESLAttackType Type)
{
	const bool bHeavy = (Type == ESLAttackType::Heavy);

	// Sha Chi (gard) yalnızca oyuncunun blok/parry'siyle erir: kendi bloğu bedava, gardı hiç kırılmaz
	if (bUseGuardBar)
	{
		return Attributes->GetMaxGuard();
	}

	if (bBlockUsesFocus)
	{
		const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
		const float Cost = bHeavy ? Feel->BlockFocusCostHeavy : Feel->BlockFocusCostLight;
		AbilitySystem->ApplyModToAttribute(USLAttributeSet::GetFocusAttribute(), EGameplayModOp::Additive, -Cost);
		MarkFocusSpent();
		return Attributes->GetFocus();
	}

	const float Cost = bHeavy ? BlockCostHeavy : BlockCostLight;
	AbilitySystem->ApplyModToAttribute(USLAttributeSet::GetStaminaAttribute(), EGameplayModOp::Additive, -Cost);
	return Attributes->GetStamina();
}

bool ASLCharacterBase::IsBlockingAgainst(const AActor* Attacker) const
{
	if (!AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Blocking)) return false;
	if (!Attacker) return true;
	// Kılıç darbesi önden tutulur; uçan kılıç gibi mermiler (karakter olmayan) yandan da tutulur
	const bool bProjectile = !Attacker->IsA<ACharacter>();
	FVector FromDirection;
	if (bProjectile)
	{
		// Mermi değdiğinde çoğu kez tam üstümüzdedir: geldiği yön uçuşunun tersidir, konumu değil
		const FVector Travel = Attacker->GetVelocity().IsNearlyZero() ? Attacker->GetActorForwardVector() : Attacker->GetVelocity();
		FromDirection = -Travel;
	}
	else
	{
		FromDirection = Attacker->GetActorLocation() - GetActorLocation();
	}
	FromDirection.Z = 0.f;
	constexpr float MinHorizontal = 0.2f;   // neredeyse dikey düşen mermi: yön yok, tepeden gelir
	if (bProjectile && FromDirection.Size() < MinHorizontal * (Attacker->GetVelocity().IsNearlyZero() ? 1.f : Attacker->GetVelocity().Size()))
	{
		return true;
	}
	const float Angle = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, FromDirection.Rotation().Yaw);
	return SLCombat::IsInBlockArc(Angle, bProjectile);
}

void ASLCharacterBase::ReceiveEvaded(AActor* Evader)
{
	if (IsDead() || !bUseGuardBar) return;
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();

	// Kırmızı boşa gitti: saldırı kesilir, Sha Chi erir; bitmediyse kısa sendeleme
	const FGameplayTagContainer AttackTags(SLGameplayTags::Ability_Attack);
	AbilitySystem->CancelAbilities(&AttackTags);
	if (DrainGuard(Feel->RedEvadeGuardDamage, Evader)) return;
	BeginStaggerWindow(Feel->RedEvadeStaggerDuration);
	SendEventToSelf(SLGameplayTags::Event_Stagger, Evader);
}

void ASLCharacterBase::ReceiveRedBlocked(AActor* Blocker)
{
	if (IsDead() || !bUseGuardBar) return;
	// Vuruşu işleyen saldırı yeteneğinin içindeyiz: kesme bir sonraki kareye
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, WeakBlocker = TWeakObjectPtr<AActor>(Blocker)]()
	{
		if (IsDead()) return;
		const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
		const FGameplayTagContainer AttackTags(SLGameplayTags::Ability_Attack);
		AbilitySystem->CancelAbilities(&AttackTags);
		if (DrainGuard(Feel->RedEvadeGuardDamage, WeakBlocker.Get())) return;   // Sha Chi bitti: tükenme zaten sersemletir
		BeginStaggerWindow(Feel->RedBlockStaggerDuration);
		SendEventToSelf(SLGameplayTags::Event_Stagger, WeakBlocker.Get());
	}));
}

void ASLCharacterBase::ChipGuardOnHit(AActor* Attacker, ESLAttackType Type)
{
	// Yalnızca gard barı olmayan (oyuncu) vurduğunda: düşmanın vuruşu oyuncuda bir şey eritmez
	const ASLCharacterBase* AttackerChar = Cast<ASLCharacterBase>(Attacker);
	if (!bUseGuardBar || (AttackerChar && AttackerChar->UsesGuardBar())) return;
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	DrainGuard(Type == ESLAttackType::Heavy ? Feel->HitGuardDamageHeavy : Feel->HitGuardDamageLight, Attacker);
}

bool ASLCharacterBase::IsArmoredMidAttack() const
{
	return HasHyperArmor() && SLAbilityQuery::IsActiveWithTag(AbilitySystem, SLGameplayTags::Ability_Attack);
}

ESLHitReaction ASLCharacterBase::PickHitReaction(bool bStaggered, bool bDown, bool bHyperArmor)
{
	if (bDown) return ESLHitReaction::None;
	if (bStaggered) return ESLHitReaction::StaggerReplay;
	return bHyperArmor ? ESLHitReaction::None : ESLHitReaction::HitReact;
}

float ASLCharacterBase::HitKnockback(ESLAttackType Type, bool bStaggered, const USLCombatFeelSettings* Feel)
{
	if (!Feel) return 0.f;
	const float Base = Type == ESLAttackType::Heavy ? Feel->HitKnockbackHeavy : Feel->HitKnockbackLight;
	return bStaggered ? Base * Feel->StaggeredKnockbackScale : Base;
}
