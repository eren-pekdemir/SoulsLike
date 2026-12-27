// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "SLPhaseShiftAbility.generated.h"

class UAnimMontage;
class UNiagaraComponent;
class UNiagaraSystem;
class UMaterialInterface;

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

	// Gövdeye (ayak dibine) bağlanan, faz 2 boyunca kalan efekt; boss ölünce söner
	UPROPERTY(EditDefaultsOnly, Category = "Phase")
	TObjectPtr<UNiagaraSystem> BodyAura;

	UPROPERTY(EditDefaultsOnly, Category = "Phase", meta = (ClampMin = "0"))
	float BodyAuraScale = 1.f;

	// Kılıcın üstüne binen parıltı katmanı (faz 2 boyunca). Tutuşma anı malzemenin IgniteTime'ına yazılır:
	// malzeme o an parlar, sonra sabit parıltıya oturur.
	UPROPERTY(EditDefaultsOnly, Category = "Phase|Blade")
	TObjectPtr<UMaterialInterface> BladeOverlay;

	// İsteğe bağlı: kılıç boyunca tutuşan parçacık efekti, bıçak üzerinde BladeFlameCount noktaya eşit aralıkla bağlanır
	UPROPERTY(EditDefaultsOnly, Category = "Phase|Blade")
	TObjectPtr<UNiagaraSystem> BladeFlame;

	UPROPERTY(EditDefaultsOnly, Category = "Phase|Blade", meta = (ClampMin = "1", ClampMax = "8"))
	int32 BladeFlameCount = 4;

	UPROPERTY(EditDefaultsOnly, Category = "Phase|Blade", meta = (ClampMin = "0"))
	float BladeFlameScale = 0.6f;

	// Tutuşma anında kılıcın ortasında bir kez patlayan efekt
	UPROPERTY(EditDefaultsOnly, Category = "Phase|Blade")
	TObjectPtr<UNiagaraSystem> BladeIgniteBurst;

	UPROPERTY(EditDefaultsOnly, Category = "Phase|Blade", meta = (ClampMin = "0"))
	float BladeIgniteScale = 0.5f;

	// Faz 2'de kıyafetteki kızıl çizgilerin parlaklığı (malzemenin LineGlow'u)
	UPROPERTY(EditDefaultsOnly, Category = "Phase", meta = (ClampMin = "0"))
	float Phase2LineGlow = 16.f;

public:
	// Faz efektlerinin bileşen etiketi (ölümde söndürmek için)
	static const FName PhaseAuraTag;
	// Kılıç alevlerinin etiketi
	static const FName BladeFlameTag;
	// Malzemedeki çizgi parlaklığı parametresi
	static const FName LineGlowParameter;
	// Kılıç parıltısında tutuşma anı parametresi
	static const FName IgniteTimeParameter;

	bool HasBladeEffect() const { return BladeOverlay != nullptr; }
	bool HasBladeParticles() const { return BladeFlame != nullptr || BladeIgniteBurst != nullptr; }

	// Kılıç alevlerinin yerleri (kılıç bileşeninin yerel uzayında), kabzadan uca BladeFlameCount nokta
	TArray<FVector> ComputeBladeFlamePoints(const class ASLCharacterBase* Boss) const;

protected:

	// Ağır an: kısa donma (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Phase", meta = (ClampMin = "0"))
	float MomentHitStop = 0.15f;

private:
	UFUNCTION() void OnShiftFinished();
	void IgniteBlade(class ASLCharacterBase* Boss) const;
	static FVector BladeLocalPoint(const class ASLCharacterBase* Boss, float Alpha);

	bool bInvulnerableActive = false;
	TWeakObjectPtr<UNiagaraComponent> Aura;
	TWeakObjectPtr<UNiagaraComponent> BodyAuraComponent;
};
