#include "Abilities/SLAbilityQuery.h"

#include "Abilities/GameplayAbility.h"

const FGameplayAbilitySpec* SLAbilityQuery::FindActiveSpec(const UAbilitySystemComponent* ASC, TSubclassOf<UGameplayAbility> Class)
{
	if (!ASC || !Class) return nullptr;
	return ASC->GetActivatableAbilities().FindByPredicate([&Class](const FGameplayAbilitySpec& Spec)
	{
		return Spec.IsActive() && Spec.Ability && Spec.Ability->IsA(Class);
	});
}

bool SLAbilityQuery::IsActive(const UAbilitySystemComponent* ASC, TSubclassOf<UGameplayAbility> Class)
{
	return FindActiveSpec(ASC, Class) != nullptr;
}

bool SLAbilityQuery::IsActiveWithTag(const UAbilitySystemComponent* ASC, const FGameplayTag& Tag)
{
	return ASC && ASC->GetActivatableAbilities().ContainsByPredicate([&Tag](const FGameplayAbilitySpec& Spec)
	{
		return Spec.IsActive() && Spec.Ability && Spec.Ability->GetAssetTags().HasTag(Tag);
	});
}

void SLAbilityQuery::CancelActive(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayAbility> Class)
{
	if (!ASC || !Class) return;

	// Önce topla, sonra kes: kesilen yeteneğin geri çağrısı listeyi değiştirebilir
	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> Handles;
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (Spec.IsActive() && Spec.Ability && Spec.Ability->IsA(Class)) Handles.Add(Spec.Handle);
	}
	for (const FGameplayAbilitySpecHandle& Handle : Handles) ASC->CancelAbilityHandle(Handle);
}
