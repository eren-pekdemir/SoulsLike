// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "SLEvadeCounterAbility.generated.h"

class ASLSlashProjectile;
class UGameplayEffect;

/**
 * Kırmızı saldırıdan tam zamanında kaçışın cevabı (tuş yok, Event.EvadeSlash tetikler):
 * oyuncu saldırana dönmüş halde yerinde üç kesiklik slash'i oynar; son kesikte (havadaki geri darbe) saldırana
 * bir kesik dalgası uçar.
 */
UCLASS()
class SOULSLIKE_API USLEvadeCounterAbility : public USLMeleeAttackAbility
{
	GENERATED_BODY()

public:
	USLEvadeCounterAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	// Kırmızıdan kaçışın cevabı hep slash kesikleri: tükenmiş boss'a infaz açmaz (fatal yalnızca öldürücü vuruşta)
	virtual bool OpensWithFinisher() const override { return false; }

	// Son kesik penceresi açılınca saldırana uçan dalga (boşsa ASLSlashProjectile)
	UPROPERTY(EditDefaultsOnly, Category = "Evade Counter")
	TSubclassOf<ASLSlashProjectile> WaveClass;

	UPROPERTY(EditDefaultsOnly, Category = "Evade Counter", meta = (ClampMin = "0"))
	float WaveDamage = 15.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evade Counter")
	TSubclassOf<UGameplayEffect> WaveDamageEffect;

private:
	void FireWave();

	TWeakObjectPtr<AActor> CounterTarget;
	FDelegateHandle TraceBeganHandle;
	int32 SwingsStarted = 0;
};
