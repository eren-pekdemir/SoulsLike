// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "SLPhaseShiftAbility.generated.h"

class UAnimMontage;
class UNiagaraComponent;
class UNiagaraSystem;

/**
 * Boss faz geçişi (Event.Boss.PhaseChange ile kendiliğinden başlar): dokunulmaz, yerinde kısa montaj,
 * kılıçta kalıcı kırmızı parıltı, ağır an (yavaş çekim + sarsıntı). Bitince beyin faz 2'ye geçer.
 * UGameplayAbility'den türer: saldırı ortasında bile meşgul kontrolüne takılmadan başlar.
 */
UCLASS()
class SOULSLIKE_API USLPhaseShiftAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	USLPhaseShiftAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	// Geçiş montajı (taunt / buff). Boşsa FallbackDuration kadar yerinde durur.
	UPROPERTY(EditDefaultsOnly, Category = "Phase")
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditDefaultsOnly, Category = "Phase", meta = (ClampMin = "0.1"))
	float FallbackDuration = 1.5f;

	// Kılıca bağlanan, faz 2 boyunca kalan efekt
	UPROPERTY(EditDefaultsOnly, Category = "Phase")
	TObjectPtr<UNiagaraSystem> WeaponAura;

	UPROPERTY(EditDefaultsOnly, Category = "Phase", meta = (ClampMin = "0"))
	float AuraScale = 1.f;

	// Ağır an: kısa donma (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Phase", meta = (ClampMin = "0"))
	float MomentHitStop = 0.15f;

private:
	UFUNCTION() void OnShiftFinished();

	bool bInvulnerableActive = false;
	TWeakObjectPtr<UNiagaraComponent> Aura;
};
