// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "SLGameplayAbility.generated.h"

UCLASS()
class SOULSLIKE_API USLGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()
	
public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr,
		const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	// Saldırı sürerken başlayabilir mi (kaçış: evet). Başlarsa saldırıyı keser.
	virtual bool CanInterruptAttack() const { return false; }

	// Kaçış sürerken başlayabilir mi (atılma saldırısı: evet). Başlarsa kaçışı keser.
	virtual bool CanInterruptDodge() const { return false; }

	// Darbe tepkisi (State.HitReact) sürerken başlayabilir mi (block: bir kılıç çarpsa da korunabilsin)
	virtual bool CanInterruptHitReact() const { return false; }

	// Düşmanların staminası yok: ne zaman saldıracağına/kaçacağına beyni karar verir
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
};
