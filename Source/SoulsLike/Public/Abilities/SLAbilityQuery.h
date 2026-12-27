// Bir karakterin yeteneklerini sorgulama ve kesme: "şu sınıftan çalışan var mı" döngüsü tek yerde.

#pragma once

#include "AbilitySystemComponent.h"
#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

namespace SLAbilityQuery
{
	/** Bu sınıftan (ya da alt sınıfından) çalışan ilk yetenek. ASC ya da sınıf null olabilir. */
	SOULSLIKE_API const FGameplayAbilitySpec* FindActiveSpec(const UAbilitySystemComponent* ASC, TSubclassOf<UGameplayAbility> Class);

	SOULSLIKE_API bool IsActive(const UAbilitySystemComponent* ASC, TSubclassOf<UGameplayAbility> Class);

	/** Bu etiketi taşıyan bir yetenek çalışıyor mu (AssetTags) */
	SOULSLIKE_API bool IsActiveWithTag(const UAbilitySystemComponent* ASC, const FGameplayTag& Tag);

	/** Bu sınıftan çalışan bütün yetenekleri keser */
	SOULSLIKE_API void CancelActive(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayAbility> Class);

	/** Çalışan yeteneğin kendisi: örneği varsa o, yoksa varsayılan nesne. Çalışmıyorsa null. */
	template <typename T>
	const T* FindActive(const UAbilitySystemComponent* ASC)
	{
		const FGameplayAbilitySpec* Spec = FindActiveSpec(ASC, T::StaticClass());
		if (!Spec) return nullptr;
		const UGameplayAbility* Instance = Spec->GetPrimaryInstance();
		return Cast<T>(Instance ? Instance : Spec->Ability.Get());
	}
}
