// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "SLFlyingSwordsAbility.generated.h"

class ASLFlyingSword;
class UMaterialInterface;
class UFXSystemAsset;
class USoundBase;

/**
 * Uçan kılıçlar (PBZ Zuo Shang): yakındaysa önce geri seker, baş üstünde kılıçları teker teker çağırır,
 * sonra sırayla oyuncunun o anki yerine fırlatır. Seride bir halka olarak kullanılır (MoveSet),
 * ardından havadan iniş gelir. Kesilirse fırlamamış kılıçlar yok olur.
 */
UCLASS()
class SOULSLIKE_API USLFlyingSwordsAbility : public USLMeleeAttackAbility
{
	GENERATED_BODY()

public:
	const UAnimMontage* GetRetreatMontage() const { return RetreatMontage; }
	float GetRetreatDashDistance() const { return RetreatDashDistance; }
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;


	float GetSwordDamage() const { return SwordDamage; }

	TSubclassOf<ASLFlyingSword> GetSwordClass() const { return SwordClass; }

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Swords", meta = (ClampMin = "1"))
	int32 SwordCount = 5;

	UPROPERTY(EditDefaultsOnly, Category = "Swords", meta = (ClampMin = "0.05"))
	float LaunchInterval = 0.35f;

	// Tüm kılıçların belirmesi (sn); ilk kılıç bu süre bitince fırlar
	UPROPERTY(EditDefaultsOnly, Category = "Swords", meta = (ClampMin = "0.05"))
	float SummonTime = 0.6f;

	// Yetenek son kılıçtan bu kadar önce biter (sn): sıradaki halka (havadan iniş) kalkmaya başlar,
	// kalan kılıçlar havada bekleyip zamanında fırlar
	UPROPERTY(EditDefaultsOnly, Category = "Swords", meta = (ClampMin = "0"))
	float RiseLeadTime = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Swords", meta = (ClampMin = "0"))
	float ArcRadius = 60.f;

	// Yayın yüksekliği (boss'un merkezinden, cm)
	UPROPERTY(EditDefaultsOnly, Category = "Swords", meta = (ClampMin = "0"))
	float ArcHeight = 120.f;

	// Yayın ileri (+) / geri (-) kayması (boss'un önüne göre, cm)
	UPROPERTY(EditDefaultsOnly, Category = "Swords")
	float ArcForward = -30.f;

	UPROPERTY(EditDefaultsOnly, Category = "Swords", meta = (ClampMin = "0"))
	float SwordDamage = 8.f;

	UPROPERTY(EditDefaultsOnly, Category = "Swords")
	TSubclassOf<ASLFlyingSword> SwordClass;

	// Her kılıç belirirken (kırmızı parlama)
	UPROPERTY(EditDefaultsOnly, Category = "Swords")
	TSoftObjectPtr<UFXSystemAsset> SummonFlash;

	UPROPERTY(EditDefaultsOnly, Category = "Swords")
	TObjectPtr<USoundBase> LaunchSound;

	// Hedef bundan yakınsa (cm) önce geri seker
	UPROPERTY(EditDefaultsOnly, Category = "Swords|Retreat", meta = (ClampMin = "0"))
	float RetreatBelowDistance = 800.f;

	UPROPERTY(EditDefaultsOnly, Category = "Swords|Retreat")
	TObjectPtr<UAnimMontage> RetreatMontage;

	// Geri çekilme: bossun shift atılması gibi yerde, sabit hızla (cm, sn)
	UPROPERTY(EditDefaultsOnly, Category = "Swords|Retreat", meta = (ClampMin = "0"))
	float RetreatDashDistance = 500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Swords|Retreat", meta = (ClampMin = "0.05"))
	float RetreatDashDuration = 0.3f;

private:
	UFUNCTION() void BeginSummon();
	UFUNCTION() void OnInterrupted();
	void SpawnSword(int32 Index);
	void LaunchSword(int32 Index);
	void LaunchSwordActor(ASLFlyingSword* Sword);

	// Yetenek erken bitti (kesilmeden): bekleyen kılıçlar boss'tan ayrılır, kendi zamanlarında fırlar
	void HandOffWaitingSwords();
	void FinishSwords();
	AActor* FindTarget() const;
	void ClearSwords();

	// Çağırma animasyonundan havadan iniş yere değene kadar boss'un kılıcı uçan kılıçlar gibi kırmızı parlar
	void SetWeaponGlow(bool bGlow);

	// Havadan iniş hiç gelmezse kırmızı en geç bu kadar sürer (sn)
	static constexpr float WeaponGlowMaxTime = 8.f;

	UPROPERTY()
	TArray<TObjectPtr<ASLFlyingSword>> Swords;

	TArray<FTimerHandle> Timers;
	TArray<FTimerHandle> LaunchTimers;   // kılıç sırasıyla
	bool bSummonStarted = false;
};
