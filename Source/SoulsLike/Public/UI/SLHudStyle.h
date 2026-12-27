// PBZ tarzı sade HUD: renkler ve Sha Chi barının durum rengi tek yerde.

#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;
struct FGameplayAttribute;

namespace SLHudStyle
{
	// Can: koyu kırmızı; iz: soluk fildişi
	inline const FLinearColor Health(0.62f, 0.06f, 0.05f);
	inline const FLinearColor Trail(0.92f, 0.86f, 0.74f, 0.85f);
	inline const FLinearColor Stamina(0.78f, 0.76f, 0.7f, 0.8f);
	// Sha Chi: sıcak altın; azalınca kızıl turuncu; tükenince beyaz-altın nabız
	inline const FLinearColor ShaChi(0.9f, 0.68f, 0.24f);
	inline const FLinearColor ShaChiCritical(0.95f, 0.26f, 0.08f);
	inline const FLinearColor ShaChiBroken(1.f, 0.95f, 0.82f);
	inline const FLinearColor NameText(0.9f, 0.87f, 0.8f, 0.95f);
	constexpr float ShaChiCriticalRatio = 0.3f;
	constexpr float BrokenPulseHz = 3.f;

	// Barların fırça dokusu (Sha Chi, boss ve oyuncu canı); renkle boyanır
	inline const TCHAR* BarTexturePath = TEXT("/Game/SoulsLike/UI/T_ShaChiBar.T_ShaChiBar");

	// Sha Chi barının rengi: tükenmişken nabız atar (Time sn), kritikken kızarır
	SOULSLIKE_API FLinearColor ShaChiColor(float Ratio, bool bBroken, float Time);

	// Barın doluluğu 0..1: değer / üst sınır (üst sınır 0 ise 0)
	SOULSLIKE_API float AttributeRatio(const UAbilitySystemComponent& ASC, const FGameplayAttribute& Value, const FGameplayAttribute& Max);
}
