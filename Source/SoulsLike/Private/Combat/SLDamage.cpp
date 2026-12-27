#include "Combat/SLDamage.h"

#include "AbilitySystemComponent.h"
#include "SLGameplayTags.h"

bool SLDamage::Apply(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, TSubclassOf<UGameplayEffect> Effect,
	float Damage, const UObject* SourceObject)
{
	if (!Source || !Target || !Effect) return false;

	FGameplayEffectContextHandle Context = Source->MakeEffectContext();
	Context.AddSourceObject(SourceObject);
	const FGameplayEffectSpecHandle Spec = Source->MakeOutgoingSpec(Effect, 1.f, Context);
	if (!Spec.IsValid()) return false;

	Spec.Data->SetSetByCallerMagnitude(SLGameplayTags::Data_Damage, Damage);
	Source->ApplyGameplayEffectSpecToTarget(*Spec.Data, Target);
	return true;
}
