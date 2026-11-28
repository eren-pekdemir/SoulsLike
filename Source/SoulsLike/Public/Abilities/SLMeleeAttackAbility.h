// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SLGameplayAbility.h"
#include "Combat/SLCombatTypes.h"
#include "SLMeleeAttackAbility.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UCameraShakeBase;
class ASLCharacterBase;

USTRUCT(BlueprintType)
struct FSLAttackStep
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditDefaultsOnly)
	float Damage = 25.f;
	
	UPROPERTY(EditDefaultsOnly) float HitStop = 0.06f;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UCameraShakeBase> CameraShake;
	UPROPERTY(EditDefaultsOnly) float ShakeScale = 1.f;
};

UCLASS()
class SOULSLIKE_API USLMeleeAttackAbility : public USLGameplayAbility
{
	GENERATED_BODY()
public:
	USLMeleeAttackAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;
	
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	UPROPERTY(EditDefaultsOnly, Category="Attack")
	ESLAttackType AttackType = ESLAttackType::Light;
	
protected:
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TArray<FSLAttackStep> Steps;

	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayEffect> DamageEffect;

	// Vuruş bloklanınca: metal çarpışması hissi (CS_Block)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Block")
	TSubclassOf<UCameraShakeBase> BlockCameraShake;

	// Bloklanan vuruşta hitstop, adımın HitStop'unun bu katı (1 = tam)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Block", meta = (ClampMin = "0", ClampMax = "2"))
	float BlockHitStopScale = 0.5f;

private:
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	FGameplayTag ComboInputTag;
	
	void PlayStep(int32 Index);

	UFUNCTION() void OnComboInput(FGameplayEventData Payload);
	UFUNCTION() void OnHandoff(FGameplayEventData Payload);
	UFUNCTION() void OnMontageFinished();
	void OnWeaponHit(AActor* Target, const FHitResult& Hit);
	static void ShakePlayerCameras(TSubclassOf<UCameraShakeBase> Shake, float Scale,
		std::initializer_list<const ASLCharacterBase*> Characters);
	FDelegateHandle WeaponHitHandle;

	UPROPERTY() TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	int32 ComboIndex = 0;
	bool bNextQueued = false;
};
