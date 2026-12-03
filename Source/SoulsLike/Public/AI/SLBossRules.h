// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

/**
 * Boss kararlarının saf hesapları: dünya, aktör ya da rastgelelik yok (zar dışarıdan gelir).
 * Beyin, saldırı görevi, faz bileşeni ve bitirici bunları çağırır; testler doğrudan dener.
 */
namespace SLBossRules
{
	// Seçim için bir serinin özeti
	struct FStringCandidate
	{
		int32 Index = INDEX_NONE;
		float MinRange = 0.f;
		float MaxRange = 0.f;
		float Weight = 0.f;
		float CooldownUntil = 0.f;
		uint8 PhaseMask = 0b01;   // bit 0 = faz 1, bit 1 = faz 2
	};

	// Ağırlıklı seçim. Faz, bekleme ve menzil (MaxRange + yürüme payı) süzer; menzil dışında
	// yürünmesi gereken seri yarım ağırlık, son kullanılan RepeatPenalty ile çarpılır.
	// Roll01: [0,1) zar. Uygun seri yoksa INDEX_NONE.
	SOULSLIKE_API int32 ChooseString(const TArray<FStringCandidate>& Candidates, float Distance, float Now,
		int32 Phase, int32 LastIndex, float RepeatPenalty, float MaxApproach, float Roll01);

	// Seri sonu savunmasız süre. Faz 2'de yalnızca temel süre kısalır, ıska payı aynen eklenir.
	SOULSLIKE_API float OpeningDuration(float OpeningTime, float WhiffBonus, bool bWhiffed, int32 Phase,
		float Phase2Scale);

	// Can eşiği yukarıdan aşağı ilk kez geçildi mi (ölümcül vuruş faz başlatmaz)
	SOULSLIKE_API bool ShouldStartPhaseShift(float OldHealth, float NewHealth, float MaxHealth, float Threshold,
		bool bAlreadyShifted);

	SOULSLIKE_API float FinisherDamage(float MaxHealth, float Fraction);

	// Kalan can hasardan büyük değilse bitirici öldürür
	SOULSLIKE_API bool FinisherIsLethal(float Health, float Damage);
}
