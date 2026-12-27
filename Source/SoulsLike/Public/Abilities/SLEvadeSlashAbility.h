// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/SLGameplayAbility.h"
#include "SLEvadeSlashAbility.generated.h"

class ASLSlashProjectile;
class UGameplayEffect;

/**
 * Kırmızı saldırıdan tam zamanında kaçışın ödülü (tuş yok, Event.EvadeSlash tetikler):
 * oyuncu kaçtığı yerden havalanır, havada kılıç savurur ve düşmana kesik dalgası uçar,
 * sonra düşmanın önüne dalar; inişte tek büyük vuruş, hemen ardından kontrol oyuncuya döner.
 * Yolu fizik çizer (yükselme ve dalış), animasyonlar yerinde oynar.
 */
UCLASS()
class SOULSLIKE_API USLEvadeSlashAbility : public USLGameplayAbility
{
	GENERATED_BODY()

public:
	USLEvadeSlashAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	// Height cm yükseğe çıkmak için dikey kalkış hızı: sqrt(2 g h)
	static float LaunchSpeed(float Height, float Gravity);

	// Dalış bitti: iniş animasyonu ve tek büyük vuruş (zamanlayıcı çağırır; testler doğrudan)
	void LandAndStrike();

	// Kontrolü oyuncuya ver (yetenek biter)
	void ReturnControl();

	float GetDiveDamage() const { return DiveDamage; }

	// Montajlar, kesik ve hasar etkisi atanmış mı (içerik testi)
	bool IsContentReady() const;

protected:
	// Havada savuruş (yerinde, kök hareketi yok)
	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash")
	TObjectPtr<UAnimMontage> AirMontage;

	// Yere iniş vuruşu
	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash")
	TObjectPtr<UAnimMontage> LandMontage;

	// Kaçtığı yerden ne kadar yükseğe çıkar (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash", meta = (ClampMin = "0"))
	float RiseHeight = 220.f;

	// Havadaki savuruşun animasyondaki anı (sn) ve gerçekte kalkıştan kaç sn sonra olacağı
	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash", meta = (ClampMin = "0"))
	float AnimSlashTime = 0.45f;

	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash", meta = (ClampMin = "0.05"))
	float SlashTime = 0.55f;

	// Kalkıştan kaç sn sonra düşmana dalar ve dalış kaç sn sürer
	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash", meta = (ClampMin = "0.05"))
	float DiveStartTime = 0.7f;

	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash", meta = (ClampMin = "0.05"))
	float DiveDuration = 0.25f;

	// Düşmanın bu kadar önüne iner (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash", meta = (ClampMin = "0"))
	float StopDistance = 110.f;

	// İnişte düşman bu kadar uzaktaysa (iniş noktasından, cm) vuruş değer
	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash", meta = (ClampMin = "0"))
	float StrikeReach = 200.f;

	// İnişten kaç sn sonra kontrol oyuncuya döner
	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash", meta = (ClampMin = "0"))
	float ControlReturnDelay = 0.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash")
	TSubclassOf<ASLSlashProjectile> SlashClass;

	// Kesik dalgası ve iniş vuruşu hasarı
	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash", meta = (ClampMin = "0"))
	float SlashDamage = 40.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash", meta = (ClampMin = "0"))
	float DiveDamage = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evade Slash")
	TSubclassOf<UGameplayEffect> DamageEffect;

private:
	void FireWave();
	void BeginDive();
	void ApplyDiveDamage(AActor* Victim) const;
	void LockMoveInput(bool bLock);

	UFUNCTION() void OnMontageEnded();

	TWeakObjectPtr<AActor> EvadeTarget;
	float GroundZ = 0.f;
	bool bLanded = false;
	bool bMoveInputLocked = false;
	FTimerHandle WaveTimer;
	FTimerHandle DiveTimer;
	FTimerHandle LandTimer;
	FTimerHandle ControlTimer;
};
