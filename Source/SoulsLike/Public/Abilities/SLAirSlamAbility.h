// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Characters/SLMovementHelpers.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "SLAirSlamAbility.generated.h"

class UCameraShakeBase;
class UFXSystemAsset;
class USoundBase;

/**
 * Havadan iniş (Skill 3): yükselir, kısa asılı kalır, hızla oyuncuya dalar.
 * Montajın kök hareketi uçuş kipinde çalışır; yetenek nasıl biterse bitsin boss yere döner.
 * İniş anı montajdaki Event.AirSlam.Land bildirimiyle gelir (efekt, ses, sarsıntı).
 */
UCLASS()
class SOULSLIKE_API USLAirSlamAbility : public USLMeleeAttackAbility
{
	GENERATED_BODY()

public:
	USLAirSlamAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	// Yer çekimi altında Time saniyede From'dan Land'e inen başlangıç hızı (yatay hız sabit)
	static FVector DiveVelocity(const FVector& From, const FVector& Land, float Time, float Gravity);

	// Dalışta yön düzeltme: kalan sürede Land'e inecek hız; son Cutoff saniyede düzeltmez (kaçış işe yarasın)
	static FVector DiveSteerVelocity(const FVector& Current, const FVector& Land, float Remaining, float Gravity,
		float Cutoff, const FVector& CurrentVelocity);

	// Hedefin StopDistance kadar önü, GroundZ yüksekliğinde; zaten yakınsa olduğu yer
	static FVector DiveLandingPoint(const FVector& From, const FVector& Target, float StopDistance, float GroundZ);

	// Dalış süresi: warp penceresi, oynatma hızı ve dalış hızlandırmasıyla
	static float DiveTime(float WindowDuration, float PlayRate, float SpeedUp);

	float GetDiveSpeedUp() const { return DiveSpeedUp; }

	// Dalış, boss ne kadar yükselirse yükselsin kalktığı yer seviyesinde biter
	virtual float GetWarpHeight() const override { return GroundZ; }

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Landing")
	TSoftObjectPtr<UFXSystemAsset> LandingEffect;

	// İnip vurduğu an kılıcın yere değdiği yerde patlama
	UPROPERTY(EditDefaultsOnly, Category = "Landing")
	TSoftObjectPtr<UFXSystemAsset> LandingBlast;

	UPROPERTY(EditDefaultsOnly, Category = "Landing", meta = (ClampMin = "0"))
	float LandingBlastScale = 1.f;

	// Patlama boss'un ayağından bu kadar önde (kılıcın yere vurduğu yer, cm)
	UPROPERTY(EditDefaultsOnly, Category = "Landing")
	float LandingBlastForward = 120.f;

	UPROPERTY(EditDefaultsOnly, Category = "Landing")
	TObjectPtr<USoundBase> LandingSound;

	UPROPERTY(EditDefaultsOnly, Category = "Landing")
	TSubclassOf<UCameraShakeBase> LandingShake;

	UPROPERTY(EditDefaultsOnly, Category = "Landing", meta = (ClampMin = "0"))
	float LandingShakeScale = 0.6f;

	// Mavi parlama (saldırı ipucu) montajın bu anında: boss en tepeye vardığında, inmeden hemen önce (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Landing", meta = (ClampMin = "0"))
	float TelegraphTime = 1.53f;

	virtual bool TelegraphsAtStepStart() const override { return false; }

	// Havadan oyuncuya dalış bu kat hızlı (animasyon da aynı oranda hızlanır, iniş anı kaymaz)
	UPROPERTY(EditDefaultsOnly, Category = "Landing", meta = (ClampMin = "1"))
	float DiveSpeedUp = 1.6f;

	// İnişin son bu kadar saniyesinde dalış oyuncuyu izlemez: tam o anda kaçan kurtulur
	UPROPERTY(EditDefaultsOnly, Category = "AirSlam", meta = (ClampMin = "0"))
	float DiveHomingCutoff = 0.12f;

private:
	UFUNCTION()
	void OnLanded(FGameplayEventData Payload);

	void SetSwordGlow(bool bOn) const;
	void ClearWeaponGlow() const;

	// İniş boyunca darbe ezicidir: block'layan geriye savrulur
	void SetCrushing(bool bCrushing);
	bool bCrushingTagAdded = false;

	// Dalış = montajdaki warp penceresi. Warp burada işe yaramıyor (inişi silip havada bırakıyor,
	// animasyonun 0,17 sn'ye sıkışık ileri hareketini ışınlanır gibi esnetiyor, hedefin tam üstünde
	// yönü kaybediyor). Yerine: kök hareket kapanır, boss oyuncuya dönüp yer çekimli düzgün bir yayla
	// pencerenin sonunda (iniş bildirimi anı) oyuncunun önüne iner.
	void BeginDive();
	void SetRootMotionPaused(bool bPaused);
	void SetDiveAnimSpeedUp(bool bFast);
	bool bDiveAnimFast = false;
	FTimerHandle DiveTimer;
	FTimerHandle DiveSteerTimer;
	float DiveEndTime = 0.f;
	void SteerDive();
	FTimerHandle TelegraphTimer;
	void PlayApexTelegraph();
	float DiveDuration = 0.f;
	FSLRootMotionMute RootMotionMute;

	// Havadayken oyuncunun kapsülünü yok sayar (üstüne çıkmasın); inince eski haline döner
	void SetPassThroughPawns(bool bPassThrough);

	TEnumAsByte<ECollisionResponse> SavedPawnResponse = ECR_Block;
	bool bPassingThroughPawns = false;
	float GroundZ = 0.f;
};
