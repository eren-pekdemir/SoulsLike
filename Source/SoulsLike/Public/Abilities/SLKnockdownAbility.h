// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "SLKnockdownAbility.generated.h"

/**
 * Yere düşme: Event.Knockdown ile başlar, State.Down verir.
 * Montaj bölümleri: "Fall" (düşüş) -> "Down" (kendine döner, yerde bekleme) -> "GetUp" (kalkış).
 * DownDuration dolunca GetUp'a atlar. Kalkış bitince denge GetUpGuardRatio oranına ayarlanır.
 */
UCLASS()
class SOULSLIKE_API USLKnockdownAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	USLKnockdownAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Knockdown")
	TObjectPtr<UAnimMontage> KnockdownMontage;

	// Yerde kalma süresi (düşüş bittikten sonra değil, yetenek başladıktan sonra)
	UPROPERTY(EditDefaultsOnly, Category = "Knockdown", meta = (ClampMin = "0"))
	float DownDuration = 2.5f;

	// Kalkınca denge MaxGuard'ın bu katından başlar
	UPROPERTY(EditDefaultsOnly, Category = "Knockdown", meta = (ClampMin = "0", ClampMax = "1"))
	float GetUpGuardRatio = 0.5f;

private:
	UFUNCTION() void OnMontageCompleted();
	UFUNCTION() void OnMontageInterrupted();
	UFUNCTION() void OnDownTimeUp();

	void FaceInstigator(const FGameplayEventData* TriggerEventData) const;
};
