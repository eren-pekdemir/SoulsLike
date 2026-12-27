// Oyuncuyu okuma: saldırısını görüp blok, kaçış ya da parry ile karşılık.
// SLEnemyBrainComponent sınıfının parçası; çekirdek SLEnemyBrainComponent.cpp'de.

#include "AI/SLEnemyBrainComponent.h"

#include "Abilities/SLAbilityQuery.h"
#include "Abilities/SLBlockAbility.h"
#include "Abilities/SLDodgeAbility.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AI/SLEnemyPersonality.h"
#include "Characters/SLEnemyCharacter.h"
#include "NavigationSystem.h"
#include "SLGameplayTags.h"

void USLEnemyBrainComponent::UpdateReading(const AActor* Target, const UAbilitySystemComponent* TargetASC)
{
	const bool bHeavyWindup = TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Attack_Heavy_Windup);
	const bool bWindup = bHeavyWindup || TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Attack_Light_Windup);
	const bool bTargetAttacking = bWindup || SLAbilityQuery::IsActive(TargetASC, USLMeleeAttackAbility::StaticClass());
	const float Time = Now();

	// 1. Yeni bir saldırının hazırlığını gördü: tepki süresi başlar
	if (bWindup && !bPrevTargetWindup && Reaction == ESLReaction::None && !bAttacking && !IsInOpening() && !IsBusy()
		&& FVector::Dist2D(GetOwner()->GetActorLocation(), Target->GetActorLocation()) <= ReactRange
		&& IsFacingUs(Target))
	{
		const FVector2D Range = GetPersonality().ReactionTime;
		Reaction = ESLReaction::Noticing;
		ReactAt = Time + FMath::FRandRange(FMath::Min(Range.X, Range.Y), FMath::Max(Range.X, Range.Y));
		bNoticedHeavy = bHeavyWindup;
	}

	switch (Reaction)
	{
	case ESLReaction::Noticing:
		if (IsBusy() || bAttacking || IsInOpening())
		{
			EndReaction();
		}
		else if (Time >= ReactAt)
		{
			// Hazırlık bitmişse geç kaldı: kılıç zaten iniyor
			if (bWindup) React(Target, bNoticedHeavy);
			else EndReaction();
		}
		break;

	case ESLReaction::Blocking:
	{
		if (bParryWindow)
		{
			// Hazırlık bitti (kılıç iniyor): pencere ParryActiveTime sonra kapanır, sonrası normal blok
			if (!bWindup && ParryCloseTime <= 0.f) ParryCloseTime = Time + ParryActiveTime;
			if (ParryCloseTime > 0.f && Time >= ParryCloseTime) SetParrying(false);
		}
		const float Held = Time - ReactionStart;
		if (!IsAbilityActive(USLBlockAbility::StaticClass()))
		{
			EndReaction();   // gard kırıldı ya da sendeledi: blok zaten bitti
		}
		else if ((!bTargetAttacking && Held >= MinBlockTime) || Held >= MaxBlockTime)
		{
			StopBlocking();
			EndReaction();
		}
		break;
	}

	case ESLReaction::Dodging:
		if (!IsAbilityActive(USLDodgeAbility::StaticClass()))
		{
			EndReaction();
		}
		break;

	default:
		break;
	}

	// 2. Oyuncunun saldırısı bitti: karşılık verdiysek açığını cezalandır
	if (bPrevTargetAttacking && !bTargetAttacking)
	{
		if (bReactedToThisAttack && FMath::FRand() < GetPersonality().PunishChance)
		{
			NextAttackTime = Time;   // blok bırakılınca hemen saldırır (jeton izin verirse)
		}
		bReactedToThisAttack = false;
	}

	bPrevTargetWindup = bWindup;
	bPrevTargetAttacking = bTargetAttacking;
}

void USLEnemyBrainComponent::React(const AActor* Target, bool bHeavy)
{
	const USLEnemyPersonality& P = GetPersonality();

	// Ağır saldırı bloğu kırar: önce kaçmayı dener. Hafif saldırı: nadiren kaçış, sonra parry, sonra blok.
	bool bDone = false;
	if (bHeavy)
	{
		bDone = (FMath::FRand() < P.DodgeChance && TryDodge(Target))
			|| (FMath::FRand() < P.BlockChance && TryBlock());
	}
	else
	{
		bDone = (FMath::FRand() < P.LightDodgeChance && TryDodge(Target))
			|| (FMath::FRand() < P.ParryChance && TryParry())
			|| (FMath::FRand() < P.BlockChance && TryBlock());
	}

	if (bDone)
	{
		bReactedToThisAttack = true;
	}
	else
	{
		EndReaction();   // bu sefer okuyamadı: vuruşu yer
	}
}

bool USLEnemyBrainComponent::TryBlock()
{
	if (!ActivateAbilityOfClass(USLBlockAbility::StaticClass())) return false;
	Reaction = ESLReaction::Blocking;
	ReactionStart = Now();
	return true;
}

bool USLEnemyBrainComponent::TryDodge(const AActor* Target)
{
	ASLEnemyCharacter* Enemy = Cast<ASLEnemyCharacter>(GetOwner());
	if (!Enemy) return false;

	// Yana ya da çapraz geriye: düz geri kaçış ağır saldırının uzun menzilinde kalır
	const FVector Forward = Enemy->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = Enemy->GetActorRightVector().GetSafeNormal2D();
	const float Side = FMath::RandBool() ? 1.f : -1.f;
	const FVector Candidates[] = {
		Right * Side, (Right * Side - Forward).GetSafeNormal2D(),
		-Right * Side, (-Right * Side - Forward).GetSafeNormal2D() };

	const FVector Start = Enemy->GetNavAgentLocation();
	for (const FVector& Dir : Candidates)
	{
		FVector Hit;
		const bool bBlocked = UNavigationSystemV1::NavigationRaycast(Enemy, Start, Start + Dir * DodgeClearance, Hit,
			nullptr, Enemy->GetController());
		if (bBlocked) continue;

		Enemy->SetDodgeDirection(Dir);
		if (!ActivateAbilityOfClass(USLDodgeAbility::StaticClass())) return false;
		Reaction = ESLReaction::Dodging;
		ReactionStart = Now();
		return true;
	}
	return false;   // her yer kapalı
}

bool USLEnemyBrainComponent::TryParry()
{
	if (!TryBlock()) return false;
	SetParrying(true);
	return true;
}

void USLEnemyBrainComponent::SetParrying(bool bParrying)
{
	// Oyuncunun parry'siyle aynı tag: ResolveHit bunu görünce saldıranı savuşturur
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		ASC->SetLooseGameplayTagCount(SLGameplayTags::State_Parrying, bParrying ? 1 : 0);
	}
	bParryWindow = bParrying;
	ParryCloseTime = 0.f;
}

void USLEnemyBrainComponent::StopBlocking()
{
	// Oyuncunun tuşu bırakması gibi: blok yeteneği "End" bölümünü oynar
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(GetOwner(),
		SLGameplayTags::Event_Input_BlockReleased, FGameplayEventData());
}

void USLEnemyBrainComponent::EndReaction()
{
	if (bParryWindow) SetParrying(false);
	Reaction = ESLReaction::None;
}

bool USLEnemyBrainComponent::IsFacingUs(const AActor* Target) const
{
	const FVector ToUs = (GetOwner()->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(ReactMaxAngle));
	return FVector::DotProduct(Target->GetActorForwardVector().GetSafeNormal2D(), ToUs) >= MinDot;
}
