// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "SLSkillAbility.generated.h"

class UNiagaraSystem;

/**
 * Özel hamle: Focus harcayan, gösterişli bir saldırı. Saldırı yeteneğinin her şeyini kullanır
 * (mıknatıs, hasar, iz, hitstop); üstüne:
 *  - başlarken Focus harcanır, ekran çakması ve kamera itmesi,
 *  - hamle boyunca dokunulmazlık,
 *  - her vuruşta kılıcın açısıyla büyük bir kesik yayı (SkillSlashEffect),
 *  - Focus kazandırmaz.
 */
UCLASS()
class SOULSLIKE_API USLSkillAbility : public USLMeleeAttackAbility
{
	GENERATED_BODY()

public:
	// Her vuruşta çıkan büyük kesik efekti (test ve okuma için)
	const UNiagaraSystem* GetSkillSlashEffect() const { return SkillSlashEffect; }

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr,
		const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	virtual bool GrantsFocus() const override { return false; }

	// Hamle sonuna kadar oynar: tık spamı ya da kaçış dışı girdi son kesikten önce kesemez
	virtual bool OpensCancelWindowEarly() const override { return false; }

	float GetFocusCost() const { return FocusCost; }
	bool UsesFocus() const { return bUsesFocus; }
	bool GrantsInvulnerability() const { return bInvulnerable; }

protected:
	// Kapalıysa Focus istemez ve harcamaz (düşman skilleri bekleme süresiyle çalışır)
	UPROPERTY(EditDefaultsOnly, Category = "Skill")
	bool bUsesFocus = true;

	// Kapalıysa hamle boyunca dokunulmazlık yok (düşman skilleri vurulabilir)
	UPROPERTY(EditDefaultsOnly, Category = "Skill")
	bool bInvulnerable = true;

	// Gereken ve harcanan Focus (bar 0..100)
	UPROPERTY(EditDefaultsOnly, Category = "Skill", meta = (ClampMin = "0"))
	float FocusCost = 50.f;

	// Her vuruşun başında kılıcın açısıyla çıkan büyük kesik (ör. Hack & Slash)
	UPROPERTY(EditDefaultsOnly, Category = "Skill")
	TObjectPtr<UNiagaraSystem> SkillSlashEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Skill", meta = (ClampMin = "0"))
	float SkillSlashScale = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Skill")
	FRotator SkillSlashRotationOffset = FRotator::ZeroRotator;

private:
	void SpawnSkillSlash();

	FDelegateHandle TraceBeganHandle;
	bool bInvulnerableActive = false;
};
