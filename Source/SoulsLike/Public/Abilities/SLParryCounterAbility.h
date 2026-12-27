// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/SLGameplayAbility.h"
#include "SLParryCounterAbility.generated.h"

class ASLSlashProjectile;
class UGameplayEffect;

/**
 * Havadan inişi savuşturunca otomatik karşı saldırı (tuş yok): oyuncu boss'a döner, havadan
 * kılıç savurur ve kılıçtan boss'a doğru bir kesik dalgası uçar (ASLSlashProjectile).
 * Boss'un saldırısı Event.ParryCounter gönderdiğinde tetiklenir (USLMeleeAttackAbility::bGrantsParryCounter).
 */
UCLASS()
class SOULSLIKE_API USLParryCounterAbility : public USLGameplayAbility
{
	GENERATED_BODY()

public:
	USLParryCounterAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	float GetSlashDamage() const { return SlashDamage; }

	bool IsTriggeredBy(const FGameplayTag& Tag) const
	{
		return AbilityTriggers.ContainsByPredicate([&Tag](const FAbilityTriggerData& Trigger) { return Trigger.TriggerTag == Tag; });
	}

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Counter")
	TObjectPtr<UAnimMontage> CounterMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Counter", meta = (ClampMin = "0.1"))
	float PlayRate = 1.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Counter")
	TSubclassOf<ASLSlashProjectile> SlashClass;

	UPROPERTY(EditDefaultsOnly, Category = "Counter", meta = (ClampMin = "0"))
	float SlashDamage = 40.f;

	UPROPERTY(EditDefaultsOnly, Category = "Counter")
	TSubclassOf<UGameplayEffect> DamageEffect;

	// Savuruşun kesik dalgasını bıraktığı an (montaj başından, sn)
	UPROPERTY(EditDefaultsOnly, Category = "Counter", meta = (ClampMin = "0"))
	float FireDelay = 0.25f;

private:
	UFUNCTION() void FireSlash();
	UFUNCTION() void OnMontageFinished();

	void StopBlocking() const;

	TWeakObjectPtr<AActor> CounterTarget;
};
