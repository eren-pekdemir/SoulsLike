// Bitirici seçimi: kime, ne zaman, hangi giriş.
// SLFinisherAbility sınıfının parçası; çekirdek SLFinisherAbility.cpp'de.

#include "Abilities/SLFinisherAbility.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Characters/SLCharacterBase.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLHitPolish.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "SLGameplayTags.h"

namespace
{
	// Bitiricileri tek tek denemek için: oyun sırasında konsola "SL.Finisher.Index 3" yaz.
	// -1 = normal (duruşa uyanlardan rastgele)
	TAutoConsoleVariable<int32> CVarFinisherIndex(
		TEXT("SL.Finisher.Index"), -1,
		TEXT("Bitirici listesinden bu sıradakini zorla (-1 = rastgele)."));

	// Range içindeki en yakın uygun karakter. Accepts(aday, yatay mesafe, bakış yönüyle nokta çarpımı).
	template <typename PredicateType>
	AActor* FindNearestFinisherTarget(const AActor& Attacker, float Range, PredicateType Accepts)
	{
		TArray<FOverlapResult> Overlaps;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(FinisherTargetSearch), false, &Attacker);
		Attacker.GetWorld()->OverlapMultiByObjectType(Overlaps, Attacker.GetActorLocation(), FQuat::Identity,
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Range), Params);

		AActor* Best = nullptr;
		float BestDistance = TNumericLimits<float>::Max();
		for (const FOverlapResult& Overlap : Overlaps)
		{
			ASLCharacterBase* Candidate = Cast<ASLCharacterBase>(Overlap.GetActor());
			if (!Candidate) continue;

			FVector ToCandidate = Candidate->GetActorLocation() - Attacker.GetActorLocation();
			ToCandidate.Z = 0.f;
			const float Distance = ToCandidate.Size();
			const float Facing = FVector::DotProduct(Attacker.GetActorForwardVector(), ToCandidate.GetSafeNormal());
			if (Distance >= BestDistance || !Accepts(*Candidate, Distance, Facing)) continue;
			BestDistance = Distance;
			Best = Candidate;
		}
		return Best;
	}
}

const USLFinisherAbility* USLFinisherAbility::FindOn(const UAbilitySystemComponent* ASC)
{
	if (!ASC) return nullptr;

	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (const USLFinisherAbility* Finisher = Cast<USLFinisherAbility>(Spec.Ability))
		{
			// Çalışma anı durumu (son bitirici zamanı) örnekte; örnek yoksa varsayılan nesne
			const UGameplayAbility* Instance = Spec.GetPrimaryInstance();
			return Instance ? Cast<USLFinisherAbility>(Instance) : Finisher;
		}
	}
	return nullptr;
}

bool USLFinisherAbility::Trigger(UAbilitySystemComponent* ASC, AActor* Attacker, AActor* Victim)
{
	if (!ASC || !Victim) return false;

	FGameplayEventData Payload;
	Payload.EventTag = SLGameplayTags::Event_Finisher;
	Payload.Instigator = Attacker;
	Payload.Target = Victim;
	return ASC->HandleGameplayEvent(SLGameplayTags::Event_Finisher, &Payload) > 0;
}

bool USLFinisherAbility::HasEntryFor(ESLFinisherPose Pose) const
{
	if (Pose == ESLFinisherPose::None) return false;

	return Finishers.ContainsByPredicate([Pose](const FSLFinisherEntry& Entry)
	{
		return Entry.Fits(Pose);
	});
}

bool USLFinisherAbility::IsLastEnemy(const AActor* Attacker, const AActor* Victim) const
{
	if (!Attacker) return false;

	const float RadiusSq = FMath::Square(LastEnemyRadius);
	for (TActorIterator<ASLEnemyCharacter> It(Attacker->GetWorld()); It; ++It)
	{
		const ASLEnemyCharacter* Enemy = *It;
		if (Enemy == Victim || Enemy == Attacker || Enemy->IsDead()) continue;
		if (FVector::DistSquared(Enemy->GetActorLocation(), Attacker->GetActorLocation()) <= RadiusSq)
		{
			return false;
		}
	}
	return true;
}

bool USLFinisherAbility::RollLethalFinisher(const AActor* Attacker, const AActor* Victim, bool bHeavyHit) const
{
	if (!Attacker) return false;
	// Fatal attack yalnızca en sonda: öldüren vuruş her zaman fatal attack olur
	if (bOnlyOnKillingBlow) return true;

	if (bAlwaysFinishLastEnemy && IsLastEnemy(Attacker, Victim)) return true;

	const float Now = Attacker->GetWorld()->GetTimeSeconds();
	if (Now - LastFinisherTime < LethalFinisherCooldown) return false;

	const float Chance = bHeavyHit ? HeavyLethalFinisherChance : LethalFinisherChance;
	return FMath::FRand() < Chance;
}

AActor* USLFinisherAbility::FindGroundTarget(const AActor* Attacker) const
{
	if (!Attacker || bOnlyOnKillingBlow || !HasEntryFor(ESLFinisherPose::Lying)) return nullptr;

	return FindNearestFinisherTarget(*Attacker, GroundFinisherRange, [this](const ASLCharacterBase& Candidate, float, float Facing)
	{
		return Candidate.GetFinisherPose() == ESLFinisherPose::Lying && Facing >= GroundFinisherMinFacingDot;
	});
}

AActor* USLFinisherAbility::FindExecutionTarget(const AActor* Attacker) const
{
	// Sha Chi kırılması fatal attack açmaz: fatal attack yalnızca öldüren vuruşta
	if (!Attacker || bOnlyOnKillingBlow || !HasEntryFor(ESLFinisherPose::Standing)) return nullptr;

	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	return FindNearestFinisherTarget(*Attacker, Feel->ExecutionRange, [Feel](const ASLCharacterBase& Candidate, float Distance, float Facing)
	{
		const bool bDown = Candidate.GetFinisherPose() == ESLFinisherPose::Lying;
		return SLHitPolish::IsExecutionTarget(Candidate.IsExhausted(), bDown, Candidate.IsDead(), Distance, Facing,
			Feel->ExecutionRange, Feel->ExecutionMinFacingDot);
	});
}

const FSLFinisherEntry* USLFinisherAbility::PickFinisher(ESLFinisherPose Pose, bool bPreferBossVictim) const
{
	if (Pose == ESLFinisherPose::None) return nullptr;

	const int32 Forced = CVarFinisherIndex.GetValueOnGameThread();
	if (Forced >= 0)
	{
		const FSLFinisherEntry* Entry = Finishers.IsValidIndex(Forced) ? &Finishers[Forced] : nullptr;
		const bool bUsable = Entry && Entry->Fits(Pose);
		GEngine->AddOnScreenDebugMessage(-1, 4.f, bUsable ? FColor::Green : FColor::Orange,
			bUsable
				? FString::Printf(TEXT("Bitirici [%d] %s"), Forced, *GetNameSafe(Entry->AttackerMontage.Get()))
				: FString::Printf(TEXT("Bitirici [%d] bu duruma uymuyor ya da montaji eksik"), Forced));
		return bUsable ? Entry : nullptr;
	}

	TArray<const FSLFinisherEntry*> Candidates;
	for (const FSLFinisherEntry& Entry : Finishers)
	{
		if (Entry.Fits(Pose)) Candidates.Add(&Entry);
	}

	if (Candidates.IsEmpty()) return nullptr;
	if (bPreferBossVictim)
	{
		TArray<const FSLFinisherEntry*> WithBossVictim = Candidates.FilterByPredicate(
			[](const FSLFinisherEntry* Entry) { return Entry->BossVictimMontage != nullptr; });
		if (!WithBossVictim.IsEmpty()) Candidates = MoveTemp(WithBossVictim);
	}

	return Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
}
