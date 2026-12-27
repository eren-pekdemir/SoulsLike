// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "SLBossPhaseComponent.generated.h"

struct FOnAttributeChangeData;

/**
 * Boss fazları: can PhaseThreshold'un altına ilk indiğinde faz geçişini o an başlatır (bir kez).
 * Sersemliği/tükenmeyi ve tüm yetenekleri (vurulma tepkisi dahil) keser, saldırı jetonunu bırakır,
 * gardı doldurur, Event.Boss.PhaseChange gönderir (GA_Boss_PhaseShift bununla başlar).
 * Yalnızca infaz/yere düşme sürüyorsa bitene kadar bekler.
 */
UCLASS(ClassGroup = (SoulsLike), meta = (BlueprintSpawnableComponent))
class SOULSLIKE_API USLBossPhaseComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	bool HasShifted() const { return bShifted; }
	float GetPhaseThreshold() const { return PhaseThreshold; }

	// Test için: canı beklemeden faz 2'ye geç (SL.Boss.Phase 2)
	void ForcePhase2();

	// Bu durumlardan biri sürerken geçiş bekler (yere düşme, infaz); sersemlik beklemez
	static const FGameplayTagContainer& GetShiftWaitTags();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Can bu orana (MaxHealth'in) inince faz 2
	UPROPERTY(EditDefaultsOnly, Category = "Phase", meta = (ClampMin = "0", ClampMax = "1"))
	float PhaseThreshold = 0.7f;

private:
	void OnHealthChanged(const FOnAttributeChangeData& Data);
	void TryStartShift();

	bool bShifted = false;
	bool bPending = false;
	FDelegateHandle HealthHandle;
	FTimerHandle RetryTimer;
};
