// Fill out your copyright notice in the Description page of Project Settings.

#include "AI/SLBossRules.h"

namespace SLBossRules
{
	int32 ChooseString(const TArray<FStringCandidate>& Candidates, float Distance, float Now, int32 Phase,
		int32 LastIndex, float RepeatPenalty, float MaxApproach, float Roll01)
	{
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

	bool FinisherIsLethal(float Health, float Damage)
	{
		return Health <= Damage;
	}
}
