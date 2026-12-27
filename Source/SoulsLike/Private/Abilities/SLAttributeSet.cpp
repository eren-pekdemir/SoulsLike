// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLAttributeSet.h"

#include "GameplayEffectExtension.h"
#include "Characters/SLCharacterBase.h"

USLAttributeSet::USLAttributeSet()
{
	InitHealth(100.f);
	InitMaxHealth(100.f);
	InitStamina(100.f);
	InitMaxStamina(100.f);
	InitGuard(100.f);
	InitMaxGuard(100.f);
	InitFocus(100.f);   // Sha-Chi gibi: dolu başlar, blok ve özel hamleler harcar
	InitMaxFocus(100.f);
}

void USLAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	NewValue = ClampToMax(Attribute, NewValue);
}

void USLAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	NewValue = ClampToMax(Attribute, NewValue);
}

float USLAttributeSet::ClampToMax(const FGameplayAttribute& Attribute, float Value) const
{
	if (Attribute == GetHealthAttribute())  return FMath::Clamp(Value, 0.f, GetMaxHealth());
	if (Attribute == GetStaminaAttribute()) return FMath::Clamp(Value, 0.f, GetMaxStamina());
	if (Attribute == GetGuardAttribute())   return FMath::Clamp(Value, 0.f, GetMaxGuard());
	if (Attribute == GetFocusAttribute())   return FMath::Clamp(Value, 0.f, GetMaxFocus());
	return Value;
}

void USLAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute != GetIncomingDamageAttribute()) return;

	const float Damage = GetIncomingDamage();
	SetIncomingDamage(0.f);                       // meta attribute: oku ve sıfırla
	if (Damage <= 0.f) return;

	ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwningActor());
	// Taban (boss faz 2'yi görmeden ölmez); zaten altındaysa yükseltme
	const float Floor = Character ? FMath::Min(Character->GetHealthFloor(), GetHealth()) : 0.f;
	SetHealth(FMath::Clamp(GetHealth() - Damage, Floor, GetMaxHealth()));

	if (Character)
	{
		AActor* Instigator = Data.EffectSpec.GetContext().GetOriginalInstigator();
		Character->HandleDamage(Damage, Instigator);
	}
}