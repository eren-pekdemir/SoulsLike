#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "SLAttributeSet.generated.h"

UCLASS()
class SOULSLIKE_API USLAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	USLAttributeSet();

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	FGameplayAttributeData IncomingDamage;
	ATTRIBUTE_ACCESSORS_BASIC(USLAttributeSet, IncomingDamage)

	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, Category = "Health")
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS_BASIC(USLAttributeSet, Health)
	
	UPROPERTY(BlueprintReadOnly, Category = "Health")
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS_BASIC(USLAttributeSet, MaxHealth)
	
	UPROPERTY(BlueprintReadOnly, Category = "Stamina")
	FGameplayAttributeData Stamina;
	ATTRIBUTE_ACCESSORS_BASIC(USLAttributeSet, Stamina)
	
	UPROPERTY(BlueprintReadOnly, Category = "Stamina")
	FGameplayAttributeData MaxStamina;
	ATTRIBUTE_ACCESSORS_BASIC(USLAttributeSet, MaxStamina)

	// Denge (gard): yalnızca bUseGuardBar açık karakterler kullanır (düşmanlar)
	UPROPERTY(BlueprintReadOnly, Category = "Guard")
	FGameplayAttributeData Guard;
	ATTRIBUTE_ACCESSORS_BASIC(USLAttributeSet, Guard)

	UPROPERTY(BlueprintReadOnly, Category = "Guard")
	FGameplayAttributeData MaxGuard;
	ATTRIBUTE_ACCESSORS_BASIC(USLAttributeSet, MaxGuard)

	// Odak: vuruş, gard kırma ve parry ile dolar, özel hamleler harcar (oyuncu)
	UPROPERTY(BlueprintReadOnly, Category = "Focus")
	FGameplayAttributeData Focus;
	ATTRIBUTE_ACCESSORS_BASIC(USLAttributeSet, Focus)

	UPROPERTY(BlueprintReadOnly, Category = "Focus")
	FGameplayAttributeData MaxFocus;
	ATTRIBUTE_ACCESSORS_BASIC(USLAttributeSet, MaxFocus)

private:
	// Can, stamina, Sha Chi ve odak 0 ile kendi üst sınırı arasında kalır; ötekiler olduğu gibi
	float ClampToMax(const FGameplayAttribute& Attribute, float Value) const;
};
