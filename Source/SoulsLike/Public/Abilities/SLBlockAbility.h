// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SLGameplayAbility.h"
#include "SLBlockAbility.generated.h"

/**
 * 
 */
UCLASS()
class SOULSLIKE_API USLBlockAbility : public USLGameplayAbility
{
	GENERATED_BODY()
public:
	USLBlockAbility();
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	
	UFUNCTION() void OnMontageFinished();
	
	UPROPERTY(EditDefaultsOnly, Category="Block") TObjectPtr<UAnimMontage> BlockMontage;
	
	UFUNCTION() void OnBlocked(FGameplayEventData Payload);
	
	UFUNCTION() void OnReleased(FGameplayEventData Payload);

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	// Oyuncu blok tuşuna bastığı andan itibaren bu kadar saniye savuşturur (parry). 0 = kapalı.
	// Düşmanlar zamanlamayla değil ParryChance ile savuşturur; pencere yalnızca oyuncuya açılır.
	UPROPERTY(EditDefaultsOnly, Category = "Block|Parry", meta = (ClampMin = "0", ClampMax = "1"))
	float ParryWindow = 0.2f;

private:
	UFUNCTION() void OnParrySuccess(FGameplayEventData Payload);
	UFUNCTION() void OnParryWindowEnd();
	void SetParrying(bool bParrying) const;
};
