#include "UI/SLHudStyle.h"

#include "AbilitySystemComponent.h"

FLinearColor SLHudStyle::ShaChiColor(float Ratio, bool bBroken, float Time)
{
	if (bBroken)
	{
		// 0..1 nabız: kızıl ile beyaz-altın arasında gidip gelir
		const float Pulse = 0.5f + 0.5f * FMath::Cos(Time * BrokenPulseHz * UE_TWO_PI);
		return FLinearColor::LerpUsingHSV(ShaChiCritical, ShaChiBroken, Pulse);
	}
	return Ratio <= ShaChiCriticalRatio ? ShaChiCritical : ShaChi;
}

float SLHudStyle::AttributeRatio(const UAbilitySystemComponent& ASC, const FGameplayAttribute& Value, const FGameplayAttribute& Max)
{
	const float MaxValue = ASC.GetNumericAttribute(Max);
	return MaxValue > 0.f ? ASC.GetNumericAttribute(Value) / MaxValue : 0.f;
}
