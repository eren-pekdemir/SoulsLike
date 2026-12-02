// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/SLDodgeAbility.h"
#include "SLDashAbility.generated.h"

/**
 * Atılma (roll yerine): yön tuşu + kaçış, kısa sürede birkaç metre kayar; yön yoksa geri adım.
 * Hareket kök hareketi kaynağıyla yapılır (animasyondan bağımsız); montaj yalnızca görüntü.
 * Atılma boyunca dokunulmazlık ve arkasında solan hayalet kopyalar.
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

private:
	void SpawnGhost();
	void EndInvulnerability();
	void FinishDash();

	FTimerHandle GhostTimer;
	FTimerHandle InvulnerableTimer;
	FTimerHandle FinishTimer;
	int32 GhostsLeft = 0;
	bool bInvulnerable = false;
};
