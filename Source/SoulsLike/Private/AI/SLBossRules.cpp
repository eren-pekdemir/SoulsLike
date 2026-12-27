// Fill out your copyright notice in the Description page of Project Settings.

#include "AI/SLBossRules.h"

namespace SLBossRules
{
	ESLAttackColor ResolveLinkColor(bool bOverrideColor, ESLAttackColor LinkColor, ESLAttackColor AbilityColor)
	{
		return bOverrideColor ? LinkColor : AbilityColor;
	}

	int32 ChooseString(const TArray<FStringCandidate>& Candidates, float Distance, float Now, int32 Phase,
		int32 LastIndex, float RepeatPenalty, float MaxApproach, float Roll01, bool bCloseInOnly)
	{
		// Geri sekmeden sonra: uyan atılma serisi varsa yalnızca onlar, bekleme süresine bakılmadan
		if (bCloseInOnly)
		{
			TArray<FStringCandidate> Closers;
			for (FStringCandidate C : Candidates)
			{
				if (!C.bGapCloser) continue;
				C.CooldownUntil = 0.f;
				Closers.Add(C);
			}
			const int32 Picked = ChooseString(Closers, Distance, Now, Phase, LastIndex, RepeatPenalty, MaxApproach, Roll01, false);
			if (Picked != INDEX_NONE) return Picked;
		}

		const uint8 PhaseBit = static_cast<uint8>(1 << FMath::Clamp(Phase - 1, 0, 7));

		TArray<TPair<int32, float>> Pool;
		float Total = 0.f;
		for (const FStringCandidate& C : Candidates)
		{
			if (C.Weight <= 0.f || !(C.PhaseMask & PhaseBit) || Now < C.CooldownUntil) continue;
			if (Distance < C.MinRange || Distance > C.MaxRange + MaxApproach) continue;

			float Weight = C.Weight;
			if (Distance > C.MaxRange) Weight *= 0.5f;
			Pool.Add({ C.Index, Weight });
			Total += Weight;
		}
		if (Pool.Num() > 1)
		{
			for (TPair<int32, float>& Entry : Pool)
			{
				if (Entry.Key != LastIndex) continue;
				Total -= Entry.Value * (1.f - RepeatPenalty);
				Entry.Value *= RepeatPenalty;
			}
		}
		if (Pool.IsEmpty() || Total <= 0.f) return INDEX_NONE;

		float Roll = FMath::Clamp(Roll01, 0.f, 1.f) * Total;
		for (const TPair<int32, float>& Entry : Pool)
		{
			Roll -= Entry.Value;
			if (Roll < 0.f) return Entry.Key;
		}
		return Pool.Last().Key;
	}

	float OpeningDuration(float OpeningTime, float WhiffBonus, bool bWhiffed, int32 Phase, float Phase2Scale)
	{
		const float Base = Phase >= 2 ? OpeningTime * Phase2Scale : OpeningTime;
		return FMath::Max(Base + (bWhiffed ? WhiffBonus : 0.f), 0.f);
	}

	bool ShouldStartPhaseShift(float OldHealth, float NewHealth, float MaxHealth, float Threshold,
		bool bAlreadyShifted)
	{
		if (bAlreadyShifted || MaxHealth <= 0.f || NewHealth <= 0.f) return false;
		const float Line = MaxHealth * Threshold;
		return OldHealth > Line && NewHealth <= Line;
	}

	float FinisherDamage(float MaxHealth, float Fraction)
	{
		return FMath::Max(MaxHealth * Fraction, 0.f);
	}

	bool ShouldContinueCombo(float Distance, float Reach)
	{
		return Distance <= Reach;
	}

	bool CanStartLink(float Distance, float MaxRange)
	{
		return Distance <= MaxRange;
	}

	float ApproachAcceptance(float MaxRange, float AgentRadius, float GoalRadius)
	{
		// Tam sınırda durup ıskalamasın: menzilin bu oranına kadar yaklaş
		constexpr float ApproachRangeRatio = 0.8f;
		return FMath::Max(MaxRange * ApproachRangeRatio - AgentRadius - GoalRadius, 0.f);
	}

	bool ShouldRetreat(float Chance, float Roll01)
	{
		return Chance > 0.f && Roll01 < Chance;
	}

	FString PickTestQuery(const FString& Console, const FString& DetailsField)
	{
		const FString Trimmed = Console.TrimStartAndEnd();
		return Trimmed.IsEmpty() ? DetailsField.TrimStartAndEnd() : Trimmed;
	}

	int32 FindTestString(const TArray<FName>& Names, const FString& Query)
	{
		const FString Trimmed = Query.TrimStartAndEnd();
		if (Trimmed.IsEmpty()) return INDEX_NONE;
		if (Trimmed.IsNumeric())
		{
			const int32 Index = FCString::Atoi(*Trimmed);
			return Names.IsValidIndex(Index) ? Index : INDEX_NONE;
		}
		for (int32 i = 0; i < Names.Num(); ++i)
		{
			if (Names[i].ToString().Equals(Trimmed, ESearchCase::IgnoreCase)) return i;
		}
		for (int32 i = 0; i < Names.Num(); ++i)
		{
			if (Names[i].ToString().Contains(Trimmed, ESearchCase::IgnoreCase)) return i;
		}
		return INDEX_NONE;
	}

	bool ShouldEndLinkEarly(bool bStepsDone, bool bCancelWindowOpen, bool bWeaponTracing, float OpenFor, float Hold)
	{
		return bStepsDone && bCancelWindowOpen && !bWeaponTracing && OpenFor >= Hold;
	}

	bool ShouldPauseWhileWaiting(bool bBoss, float PauseChance, float Roll01)
	{
		return !bBoss && Roll01 < PauseChance;
	}

	bool FinisherIsLethal(float Health, float Damage)
	{
		return Health <= Damage;
	}

	AActor* PickCombatTarget(AActor* SeenPlayer, AActor* PracticeTarget)
	{
		return SeenPlayer ? SeenPlayer : PracticeTarget;
	}
}
