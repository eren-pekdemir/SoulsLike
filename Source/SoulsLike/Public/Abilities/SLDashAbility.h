// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/SLDodgeAbility.h"
#include "Abilities/SLDodgeRules.h"
#include "SLDashAbility.generated.h"

class ACharacter;

/**
 * Kaçış: yön tuşu + kaçış kısa bir adım atar; yön yoksa geri adım. Adımın hemen ardından
 * (RollChainWindow) tekrar basılırsa aynı yöne takla. Takla taklaya bağlanmaz.
 * Hareket kök hareketi kaynağıyla yapılır (animasyondan bağımsız); montaj yalnızca görüntü.
 * Hareket boyunca dokunulmazlık; ayak hizasında toz (hayalet sayısı ayardan, varsayılan 0).
 * Kaçış yeteneğinden türer: atılma saldırısı, düşman beyni ve iptal kuralları aynen çalışır.
 * Ayarlar: Project Settings -> SoulsLike Combat Feel -> Dash.
 */
UCLASS()
class SOULSLIKE_API USLDashAbility : public USLDodgeAbility
{
	GENERATED_BODY()

public:
	USLDashAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	static const FName RootMotionName;

	// Zincir: sıradaki basış adım mı takla mı (Now anındaki)
	ESLDodgeMove PeekNextMove(float Now, float ChainWindow) const;
	void RecordMoveEnd(ESLDodgeMove Move, float EndTime);
	// Kusursuz kaçış gibi kesmeler: sıradaki basış adım olsun
	void ResetChain();

protected:
	// Takla montajları: DirectionalMontages ile aynı 8 yön sırası
	UPROPERTY(EditDefaultsOnly, Category = "Dash")
	TArray<TObjectPtr<UAnimMontage>> RollMontages;

private:
	void SpawnDust(const ACharacter* Character) const;
	void SpawnGhost();
	void EndInvulnerability();
	void FinishDash();

	FTimerHandle GhostTimer;
	FTimerHandle InvulnerableTimer;
	FTimerHandle FinishTimer;
	int32 GhostsLeft = 0;
	bool bInvulnerable = false;

	// Zincir için: son hareket ve bitiş zamanı (örnek aktör başına tek, kalıcı)
	ESLDodgeMove CurrentMove = ESLDodgeMove::Step;
	ESLDodgeMove LastMove = ESLDodgeMove::Step;
	float LastMoveEndTime = -100.f;

	// Kesilirse (kusursuz kaçış) durdurulacak montaj
	TWeakObjectPtr<UAnimMontage> PlayedMontage;

	// Takla hızının zaman eğrisi (sonda yavaşlar); ilk taklada kurulur
	UPROPERTY(Transient)
	TObjectPtr<class UCurveFloat> RollStrengthCurve;

	// Kilitliyken takla: karakter hedefe dönmesin diye kapatılan ayar, bitince geri açılır
	bool bRestoreControllerRotation = false;
};
