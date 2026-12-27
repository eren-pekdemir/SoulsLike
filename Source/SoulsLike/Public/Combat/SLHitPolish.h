// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Combat/SLCombatTypes.h"

class AActor;
class USLCombatFeelSettings;
struct FSLRumbleSpec;

// Gamepad titreşimi türleri
enum class ESLRumble : uint8 { LightHit, HeavyHit, TookHit, Parry };

/**
 * Vuruş hissi paketi: flaş, kombo kapanışı, kan/et katmanı, titreşim, infaz, müzik kuralları.
 * Saf fonksiyonlar test edilir; PlayRumble dünyaya dokunur.
 */
namespace SLHitPolish
{
	// Ete değen vuruş mu (flaş, kan, et sesi): yalnızca hasar veren sonuçlar
	SOULSLIKE_API bool IsFleshHit(ESLHitResult Result);

	// Saldıranın kılıç çarpma efekti (kıvılcım) oynasın mı: düşmana değen et vuruşunda hayır, orada kan konuşur
	SOULSLIKE_API bool PlaysImpactSparks(ESLHitResult Result, bool bVictimIsPlayer);

	// Flaş rengi (parlaklık katıyla): oyuncu vurulunca kırmızı, ağır vuruş sıcak, hafif beyaz
	SOULSLIKE_API FLinearColor HitFlashColor(ESLAttackType Type, bool bVictimIsPlayer, const USLCombatFeelSettings* Settings);

	// Flaş anında tam parlak, süre boyunca doğrusal söner; süre dışında 0
	SOULSLIKE_API float HitFlashAlpha(float Elapsed, float Duration);

	// Oyuncunun hafif zincirinin son adımı mı (tek adımlı saldırılar kapanış sayılmaz)
	SOULSLIKE_API bool IsComboCloser(bool bAttackerIsPlayer, ESLAttackType Type, bool bLastStep, int32 StepCount);

	// Sha Chi kırılma ödülü: oyuncunun sersemleyen (Sha Chi'si bitmiş) düşmana vuruşu Multiplier kat
	SOULSLIKE_API float StunnedDamage(float Base, bool bAttackerIsPlayer, bool bVictimExhausted, float Multiplier);

	// Titreşim ayarı (kapalıysa yoğunluk 0)
	SOULSLIKE_API FSLRumbleSpec RumbleFor(ESLRumble Kind, const USLCombatFeelSettings* Settings);

	// Oyuncu karakterse onun gamepad'i titrer
	SOULSLIKE_API void PlayRumble(const AActor* Character, ESLRumble Kind);

	// Tükenmiş (Sha Chi'si bitmiş), ayakta, yaşayan hedef önünde ve menzildeyse infaz edilebilir
	SOULSLIKE_API bool IsExecutionTarget(bool bExhausted, bool bDown, bool bDead, float Distance, float FacingDot,
		float Range, float MinFacingDot);

	// Faz parçası: faz 1 -> 0, faz 2 -> 1; liste kısaysa son parça. Liste boşsa INDEX_NONE.
	SOULSLIKE_API int32 PhaseTrackIndex(int32 Phase, int32 NumTracks);

	// Müzik değişsin mi: yeni parça var ve çalandan farklı
	SOULSLIKE_API bool ShouldSwitchTrack(const UObject* Current, const UObject* Next);
}
