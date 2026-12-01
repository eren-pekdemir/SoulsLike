// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SLGameplayAbility.h"
#include "SLDodgeAbility.generated.h"

/**
 * 
 */
UCLASS()
class SOULSLIKE_API USLDodgeAbility : public USLGameplayAbility
{
	GENERATED_BODY()
public:
	USLDodgeAbility();
	
	// Tempo: kaçış saldırının her anında (hazırlıkta da) başlayabilir
	virtual bool CanInterruptAttack() const override { return true; }

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
protected:
	// Saat yönünde: F, F_R45, F_R90, B_R45, B, B_L45, F_L90, F_L45
	UPROPERTY(EditDefaultsOnly, Category = "Dodge")
	TArray<TObjectPtr<UAnimMontage>> DirectionalMontages;
	
	UFUNCTION() void OnMontageFinished();
};
