// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Combat/SLCombatTypes.h"

class UFXSystemAsset;
class UFXSystemComponent;
class USoundBase;
class USLVoiceSet;
class USLEffectTheme;
class UNiagaraSystem;
class USLCombatFeelSettings;

// Dövüş geri bildirimi: efekt çıkarma, ses seçme ve hangi katmanın çalacağına dair kurallar
namespace SLFeedbackFX
{
	/**
	 * Count sesten hangisi? Roll (0..Count-1) aynen döner; ama son çalanla aynıysa bir sonrakine geçer.
	 * Liste boşsa INDEX_NONE. Tek ses varsa hep 0.
	 */
	SOULSLIKE_API int32 PickNoRepeat(int32 Count, int32 LastIndex, int32 Roll);

	/**
	 * Efekt/ses bir kez yüklenince bellekte kalsın: yoksa çöp toplayıcı atar ve sonraki vuruşta diskten
	 * eşzamanlı yeniden yüklenir (her seferinde takılma). Null güvenli.
	 */
	SOULSLIKE_API void Keep(UObject* Asset);
	SOULSLIKE_API bool IsKept(const UObject* Asset);

	/** Yükler ve bellekte tutar (LoadSynchronous yerine, oyun sırasında) */
	template <typename T>
	T* LoadKept(const TSoftObjectPtr<T>& Asset)
	{
		T* Loaded = Asset.LoadSynchronous();
		Keep(Loaded);
		return Loaded;
	}

	/** Listeden rastgele, son çalandan farklı bir ses yükler; InOutLastIndex güncellenir. Liste boşsa null. */
	SOULSLIKE_API USoundBase* LoadNoRepeat(const TArray<TSoftObjectPtr<USoundBase>>& Sounds, int32& InOutLastIndex);

	/** Ses listesi: düşmanın setinde o tür doluysa o, yoksa genel ayarlardaki liste. */
	SOULSLIKE_API const TArray<TSoftObjectPtr<USoundBase>>& ResolveVoice(const USLVoiceSet* Set, ESLVoice Voice,
		const USLCombatFeelSettings* Global);

	/**
	 * Kılıç izi: temada varsa o (ağır iz boşsa temanın hafif izi), yoksa genel ayarlar
	 * (genelde ağır iz boşsa hafif iz). Hiçbiri yoksa boş.
	 */
	SOULSLIKE_API TSoftObjectPtr<UNiagaraSystem> ResolveTrail(const USLEffectTheme* Theme,
		const USLCombatFeelSettings* Global, bool bHeavy);

	/** Vuruş efekti: temada varsa o, yoksa genel ayarlar. Hiçbiri yoksa boş. */
	SOULSLIKE_API TSoftObjectPtr<UFXSystemAsset> ResolveImpact(const USLEffectTheme* Theme,
		const USLCombatFeelSettings* Global);

	/**
	 * Vuruş efektinin yönü: X ekseni kılıcın savrulduğu yönde (çizgi şeklindeki efektler ekranda kesik gibi
	 * yatsın, kameraya ucundan bakmasın), Z ekseni yüzey normaline yakın. Savrulma yoksa normale bakar.
	 */
	SOULSLIKE_API FRotator ImpactRotation(const FVector& SweepDelta, const FVector& ImpactNormal);

	/** Kan çıkış noktası: vuruş noktası kemikten BodyRadius'tan uzaksa gövde yüzeyine (kemiğe doğru) çekilir. */
	SOULSLIKE_API FVector BloodAnchor(const FVector& Impact, const FVector& BoneLocation, float BodyRadius);

	/** Kanın fışkırma yönü: yaradan dışarı, biraz da kılıcın savrulduğu yöne. Birim vektör. */
	SOULSLIKE_API FVector BloodDirection(const FVector& SweepDelta, const FVector& Outward, float AlongCut = 0.7f);

	/** Boss'un ağır saldırısı temas edince savunanın ayağının dibinde yer efekti çıkar. */
	SOULSLIKE_API bool ShouldPlayHeavyGround(bool bAttackerIsBoss, bool bAttackerIsPlayer, ESLAttackType AttackType);

	/** Saldırı ipucu parlaması: sürenin ilk %20'sinde 0'dan 1'e yanar, sonra 0'a söner. Dışında 0. */
	SOULSLIKE_API float FlashAlpha(float Elapsed, float Duration);

	/** Efekt kendiliğinden bitmez mi (Niagara / Cascade döngüsü). Tek seferlik çarpma efektleri döngülü olmamalı. */
	SOULSLIKE_API bool IsLoopingEffect(const UFXSystemAsset* Effect);

	/** Çarpma noktası; süpürme değmeden içeride başladıysa (ImpactPoint sıfır) süpürmenin konumu */
	SOULSLIKE_API FVector ImpactLocation(const FHitResult& Hit);

	/** Niagara ya da Cascade efektini bir noktada çıkarır. Efekt ya da dünya yoksa null. */
	SOULSLIKE_API UFXSystemComponent* SpawnAt(const UObject* WorldContext, UFXSystemAsset* Effect,
		const FVector& Location, const FRotator& Rotation, float Scale);
}
