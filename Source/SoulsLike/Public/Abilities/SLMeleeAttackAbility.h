// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SLGameplayAbility.h"
#include "Combat/SLCombatTypes.h"
#include "SLMeleeAttackAbility.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UCameraShakeBase;
class ASLCharacterBase;

USTRUCT(BlueprintType)
struct FSLAttackStep
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditDefaultsOnly)
	float Damage = 25.f;
	
	UPROPERTY(EditDefaultsOnly) float HitStop = 0.06f;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UCameraShakeBase> CameraShake;
	UPROPERTY(EditDefaultsOnly) float ShakeScale = 1.f;

	// Mıknatıs: bu adım hedefin bu kadar önünde durur (cm, kılıç menzili)
	UPROPERTY(EditDefaultsOnly, Category = "Magnetism") float WarpStopDistance = 110.f;
};

UCLASS()
class SOULSLIKE_API USLMeleeAttackAbility : public USLGameplayAbility
{
	GENERATED_BODY()
public:
	USLMeleeAttackAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;
	
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	UPROPERTY(EditDefaultsOnly, Category="Attack")
	ESLAttackType AttackType = ESLAttackType::Light;

	// Yapay zekâ komboyu sürdürmek için bu olayı gönderir (oyuncunun tıklaması gibi)
	FGameplayTag GetComboInputTag() const { return ComboInputTag; }

	// Şu an oynayan kombo adımı (0'dan)
	int32 GetComboIndex() const { return ComboIndex; }

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TArray<FSLAttackStep> Steps;

	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayEffect> DamageEffect;

	// Vuruş bloklanınca: metal çarpışması hissi (CS_Block)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Block")
	TSubclassOf<UCameraShakeBase> BlockCameraShake;

	// Bloklanan vuruşta hitstop, adımın HitStop'unun bu katı (1 = tam)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Block", meta = (ClampMin = "0", ClampMax = "2"))
	float BlockHitStopScale = 0.5f;

	// --- Saldırı mıknatısı (Motion Warping) ---
	// Montajdaki "Motion Warping" penceresinin Warp Target Name'i bununla aynı olmalı
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Magnetism")
	FName WarpTargetName = TEXT("AttackTarget");

	// Bu menzildeki hedefe yönelir (cm). Daha uzaktaysa saldırı normal oynar.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Magnetism", meta = (ClampMin = "0"))
	float MagnetRange = 500.f;

	// Hareket yönünden en fazla bu kadar sapan hedef seçilir (derece)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Magnetism", meta = (ClampMin = "0", ClampMax = "180"))
	float MagnetMaxAngle = 90.f;

private:
	// Her adım başlarken hedefe göre warp noktasını günceller (hedef yoksa siler)
	void UpdateWarpTarget(const FSLAttackStep& Step) const;

	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	FGameplayTag ComboInputTag;
	
	void PlayStep(int32 Index);

	UFUNCTION() void OnComboInput(FGameplayEventData Payload);
	UFUNCTION() void OnHandoff(FGameplayEventData Payload);
	UFUNCTION() void OnMontageFinished();
	void OnWeaponHit(AActor* Target, const FHitResult& Hit);

	// Bitirici kuralları: başlattıysa true
	bool TryGroundFinisher();
	bool TryLethalFinisher(ASLCharacterBase* Victim);
	static void ShakePlayerCameras(TSubclassOf<UCameraShakeBase> Shake, float Scale,
		std::initializer_list<const ASLCharacterBase*> Characters);
	FDelegateHandle WeaponHitHandle;

	// Hazırlık: montaj başından ilk WeaponTrace penceresine kadar sahibine Windup tag'i konur.
	// Montajlara elle bir şey eklemek gerekmez; yapay zekâ bu tag'i görüp tepki verir.
	void BeginWindup(const UAnimMontage* Montage);
	void EndWindup();
	FGameplayTag GetWindupTag() const;

	// Montajda kılıcın vurmaya başladığı an (sn, oynatma hızı hesaba katılmış). Yoksa -1.
	static float FindFirstHitTime(const UAnimMontage* Montage);

	FTimerHandle WindupTimer;

	UPROPERTY() TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	int32 ComboIndex = 0;
	bool bNextQueued = false;
};
