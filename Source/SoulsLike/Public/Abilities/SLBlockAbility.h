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
};
