// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Characters/SLMovementHelpers.h"
#include "SLGameplayAbility.h"
#include "Animation/AnimTypes.h"
#include "SLRetreatHopAbility.generated.h"

class UAnimMontage;
class UFXSystemAsset;
class USoundBase;

// Geri çekilme biçimi: havalanıp sıçrama (Jump B) ya da oyuncunun shift'i gibi yerde hızlı atılma
UENUM(BlueprintType)
enum class ESLRetreatStyle : uint8
{
	Hop,
	Dash
};

/**
 * Saldırıp geri sekme (PBZ): düşman hafifçe havalanarak geriye sıçrar.
 * Yolu fizik çizer (havalanır, HopDistance geri, yere iner); animasyonun havada kalan kısmı uçuşa yayılır.
 * Style = Dash: aynı mesafeyi yerde, DashDuration içinde sabit hızla atılarak gider (hayalet izi, toz).
 */
UCLASS()
class SOULSLIKE_API USLRetreatHopAbility : public USLGameplayAbility
{
	GENERATED_BODY()

public:
	USLRetreatHopAbility();

	const UAnimMontage* GetHopMontage() const { return HopMontage; }
	ESLRetreatStyle GetStyle() const { return Style; }
	const UAnimMontage* GetDashMontage() const { return DashMontage; }
	float GetDashDuration() const { return DashDuration; }
	void SetStyleForTest(ESLRetreatStyle InStyle) { Style = InStyle; }
	static const FName DashRootMotionName;
	float GetHopDistance() const { return HopDistance; }
	float GetHopAirTime() const { return HopAirTime; }
	float GetLandRecovery() const { return LandRecovery; }
	float GetHopGravityScale() const { return HopGravityScale; }

	// Balistik sıçrayışın tepe yüksekliği (cm): g·t²/8
	static float HopApexHeight(float AirTime, float Gravity) { return Gravity * AirTime * AirTime / 8.f; }
	float GetAnimTakeoffTime() const { return AnimTakeoffTime; }
	float GetPlayRate() const { return PlayRate; }
	int32 GetGhostCount() const { return GhostCount; }
	bool HasTakeoffSound() const { return !TakeoffSound.IsNull(); }
	bool HasLandSound() const { return !LandSound.IsNull(); }

	// İnişte ayak dibinde çıkan efekt: kendi LandEffect'i, yoksa dash tozu
	TSoftObjectPtr<UFXSystemAsset> GetLandEffect() const;

	// Hedefin tam tersine Distance kadar ötede, aynı zemin seviyesinde iniş noktası.
	// Hedef yoksa / üst üsteyse Forward'ın tersine.
	static FVector HopLandingPoint(const FVector& From, const FVector& Target, float Distance, const FVector& Forward);

	// From'dan Target'a bakan yaw; üst üste ise CurrentYaw korunur
	static float FacingYaw(const FVector& From, const FVector& Target, float CurrentYaw);

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	// Sıçrama mı atılma mı (deneme: Jump B yerine atılma)
	UPROPERTY(EditDefaultsOnly, Category = "Retreat")
	ESLRetreatStyle Style = ESLRetreatStyle::Hop;

	// Atılma: görüntü montajı (geri adım/atılma); hareketi kök hareketi kaynağı yapar
	UPROPERTY(EditDefaultsOnly, Category = "Retreat|Dash", meta = (EditCondition = "Style == ESLRetreatStyle::Dash"))
	TObjectPtr<UAnimMontage> DashMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Retreat|Dash", meta = (ClampMin = "0.1", EditCondition = "Style == ESLRetreatStyle::Dash"))
	float DashMontageRate = 1.4f;

	// HopDistance'ı bu kadar sürede gider (sn): oyuncunun shift'i gibi hızlı
	UPROPERTY(EditDefaultsOnly, Category = "Retreat|Dash", meta = (ClampMin = "0.05", EditCondition = "Style == ESLRetreatStyle::Dash"))
	float DashDuration = 0.3f;

	// Atılırken bırakılan hayalet sayısı (GhostInterval aralıkla)
	UPROPERTY(EditDefaultsOnly, Category = "Retreat|Dash", meta = (ClampMin = "0", EditCondition = "Style == ESLRetreatStyle::Dash"))
	int32 DashGhostCount = 4;

	// Geriye sıçrama (root motion açık)
	UPROPERTY(EditDefaultsOnly, Category = "Retreat")
	TObjectPtr<UAnimMontage> HopMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Retreat", meta = (ClampMin = "0.1"))
	float PlayRate = 1.3f;

	// Kalkışta ayak dibinde (ör. kara duman)
	UPROPERTY(EditDefaultsOnly, Category = "Retreat")
	TSoftObjectPtr<UFXSystemAsset> TakeoffEffect;

	// Yere değdiği an ayak dibinde (ör. toz). Boşsa genel dash tozu.
	UPROPERTY(EditDefaultsOnly, Category = "Retreat")
	TSoftObjectPtr<UFXSystemAsset> LandEffect;

	// Geriye sıçrama mesafesi (cm). Yolu fizik çizer (animasyon kökü yok sayılır): yerinde zıplamaz.
	UPROPERTY(EditDefaultsOnly, Category = "Retreat", meta = (ClampMin = "0"))
	float HopDistance = 750.f;

	// Havada kalma süresi (sn); yükseklik buna göre (0,7 sn ≈ 60 cm)
	UPROPERTY(EditDefaultsOnly, Category = "Retreat", meta = (ClampMin = "0.1"))
	float HopAirTime = 0.7f;

	// Animasyonda ayakların yerden kesildiği ve yere değdiği an (animasyon saniyesi). Aradaki kısım
	// uçuş süresine yayılır: iniş pozu boss yere değince gelir.
	UPROPERTY(EditDefaultsOnly, Category = "Retreat", meta = (ClampMin = "0"))
	float AnimTakeoffTime = 0.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Retreat", meta = (ClampMin = "0"))
	float AnimLandTime = 0.47f;

	// Havadayken oyuncuya dönme hızı; indiğinde yüzü oyuncuya dönük olur
	UPROPERTY(EditDefaultsOnly, Category = "Retreat", meta = (ClampMin = "0"))
	float HopTurnSpeed = 10.f;

	// Sıçrayışta yerçekimi çarpanı: kısa uçuşta da tepe yüksek kalsın (ağır ama hızlı zıplama)
	UPROPERTY(EditDefaultsOnly, Category = "Retreat|Feel", meta = (ClampMin = "0.1"))
	float HopGravityScale = 1.f;

	// İnişten sonra bu kadar (sn) toparlanır, sonra animasyonun kalanını beklemeden biter
	UPROPERTY(EditDefaultsOnly, Category = "Retreat|Feel", meta = (ClampMin = "0"))
	float LandRecovery = 0.2f;

	// Uçuşta bırakılan hayalet izi (dash gibi)
	UPROPERTY(EditDefaultsOnly, Category = "Retreat|Feel", meta = (ClampMin = "0"))
	int32 GhostCount = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Retreat|Feel", meta = (ClampMin = "0.01"))
	float GhostInterval = 0.07f;

	// Kalkışta hışırtı, inişte ayak sesi
	UPROPERTY(EditDefaultsOnly, Category = "Retreat|Feel")
	TSoftObjectPtr<USoundBase> TakeoffSound;

	UPROPERTY(EditDefaultsOnly, Category = "Retreat|Feel")
	TSoftObjectPtr<USoundBase> LandSound;

	UFUNCTION() void OnMontageFinished();

private:
	void StartDash(ACharacter* Character);
	void OnDashEnded();
	UAnimMontage* GetPlayedMontage() const { return Style == ESLRetreatStyle::Dash ? DashMontage.Get() : HopMontage.Get(); }

	void FaceTarget(float DeltaTime, bool bSnap);
	void Takeoff();
	void OnHopLanded();

	// İki tarzın ortak parçaları: hışırtı + hayalet izi (başlarken), ayak dibinde toz + toparlanma (dururken)
	void PlayTakeoffTrail(int32 NumGhosts);
	void Settle(const ACharacter& Character);

	void SetRootMotionIgnored(bool bIgnored);
	void SpawnGhost();
	void FinishRecovery();
	void PlayHopSound(const TSoftObjectPtr<USoundBase>& Sound) const;

	static constexpr float RecoveryBlendOut = 0.2f;
	int32 GhostsLeft = 0;
	float SavedGravityScale = 1.f;
	bool bGravityBoosted = false;
	void RestoreGravity();
	FTimerHandle GhostTimer;
	FTimerHandle RecoveryTimer;

	TWeakObjectPtr<AActor> HopTarget;
	FTimerHandle FaceTimer;
	FTimerHandle TakeoffTimer;
	FTimerHandle LandTimer;
	FSLRootMotionMute RootMotionMute;
};
