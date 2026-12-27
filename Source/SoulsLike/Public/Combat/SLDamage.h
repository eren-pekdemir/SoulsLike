// Bloktan geçmiş (ya da bloklanamaz) hasarı uygulama: kılıç dalgası, uçan kılıç ve dalış aynı yolu kullanır.

#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

class UAbilitySystemComponent;
class UGameplayEffect;

namespace SLDamage
{
	/** Hasar efektini Damage değeriyle (Data.Damage) hedefe uygular. Eksik parça varsa false, hiçbir şey yapmaz. */
	SOULSLIKE_API bool Apply(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target,
		TSubclassOf<UGameplayEffect> Effect, float Damage, const UObject* SourceObject);
}
