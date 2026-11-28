// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "GameFramework/Character.h"
#include "Combat/SLCombatTypes.h"
#include "SLCharacterBase.generated.h"


class USLAttributeSet;
class UGameplayAbility;
class UGameplayEffect;
class USLCombatComponent;

UCLASS(Abstract)
class SOULSLIKE_API ASLCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ASLCharacterBase();
	
	virtual bool IsStrafing() const { return false; }
	
	UStaticMeshComponent* GetWeaponMesh() const { return WeaponMesh; }
	
	virtual void HandleDamage(float Damage, AActor* DamageInstigator);
	bool IsDead() const;
	
	void ApplyHitStop(float Duration);
	
	ESLHitResult ResolveHit(AActor* Attacker, ESLAttackType Type);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USLAttributeSet> Attributes;
	
	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;
	
	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TArray<TSubclassOf<UGameplayEffect>> StartupEffects;
	
	UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USLCombatComponent> Combat;
	
	virtual void Die(AActor* Killer);
	
	// Ölüm montajları, saldıranın yönüne göre ("Önde" = saldıran karşıda)
	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> DeathFrontMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> DeathBackMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> DeathLeftMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> DeathRightMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Block") float BlockCostLight = 15.f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Block") float BlockCostHeavy = 35.f;

	// Açıksa blok Stamina yerine Guard (denge) harcar: düşmanlar
	UPROPERTY(EditDefaultsOnly, Category = "Block") bool bUseGuardBar = false;

	UPROPERTY(EditDefaultsOnly, Category = "Block") float GuardDamageLight = 15.f;

	UPROPERTY(EditDefaultsOnly, Category = "Block") float GuardDamageHeavy = 50.f;

	// Her bloklanan darbede uygulanır; State.GuardRegenDelay vererek dolumu bir süre durdurur
	UPROPERTY(EditDefaultsOnly, Category = "Block") TSubclassOf<UGameplayEffect> GuardRegenDelayEffect;

	void ApplyEffectToSelf(TSubclassOf<UGameplayEffect> EffectClass);

private:
	FTimerHandle HitStopTimer;

	// Blok kaynağını (Guard ya da Stamina) düşürür, kalan değeri döner
	float SpendBlockResource(ESLAttackType Type);
	void SendEventToSelf(FGameplayTag EventTag, AActor* EventInstigator);
};
