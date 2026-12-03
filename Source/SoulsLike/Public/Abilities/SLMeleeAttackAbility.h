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

	UPROPERTY(EditAnywhere)
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditAnywhere)
	float Damage = 25.f;
	
	UPROPERTY(EditAnywhere) float HitStop = 0.06f;
	UPROPERTY(EditAnywhere) TSubclassOf<UCameraShakeBase> CameraShake;
	UPROPERTY(EditAnywhere) float ShakeScale = 1.f;

	// Mıknatıs: bu adım hedefin bu kadar önünde durur (cm, kılıç menzili)
	UPROPERTY(EditAnywhere, Category = "Magnetism") float WarpStopDistance = 110.f;
};

// Ek bir kombo zinciri (ilk zincir yeteneğin kendi Steps listesi)
USTRUCT(BlueprintType)
struct FSLComboChain
{
	GENERATED_BODY()

	// Sadece okunurluk için (ör. "A 1-6-5-3")
	UPROPERTY(EditAnywhere)
	FName Name;

	UPROPERTY(EditAnywhere)
	TArray<FSLAttackStep> Steps;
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

	// Montaj oynatma hızı: tempo için (oyuncu ~1.2). Hazırlık süresi ve adalet kontrolü buna göre hesaplanır.
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0.5", ClampMax = "2"))
	float PlayRate = 1.f;

	// Kaçışın içinden başlayabilir (atılma saldırısı). Başlarsa kaçışı keser.
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	bool bCanInterruptDodge = false;

	virtual bool CanInterruptDodge() const override { return bCanInterruptDodge; }

	// Bu saldırı isabet edince sahibine Focus kazandırır mı (özel hamleler kazandırmaz)
	virtual bool GrantsFocus() const { return true; }

	// İptal penceresi ilk kesikten sonra mı açılsın (tempo), yoksa adımın son kesiğinden sonra mı (özel hamleler)
	virtual bool OpensCancelWindowEarly() const { return true; }

	// Yön tuşu saldırıyı bırakabilir mi: kılıç vurmuş, sonraki tık beklenmiyor ve tıklamaya kısa bir süre tanınmış
	bool CanMoveCancel() const;

	// Kılıç vurduktan sonra yön tuşunun saldırıyı kesmesi için beklenecek süre (sn): bu sürede tıklanırsa kombo sürer
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0"))
	float MoveCancelDelay = 0.25f;

	// Yapay zekâ komboyu sürdürmek için bu olayı gönderir (oyuncunun tıklaması gibi)
	FGameplayTag GetComboInputTag() const { return ComboInputTag; }

	// Şu an oynayan kombo adımı (0'dan)
	int32 GetComboIndex() const { return ComboIndex; }

	// Parry de blok da tutmaz: kaç ya da ye (kırmızı Killer Move)
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	bool bUnblockable = false;

	bool IsUnblockable() const { return bUnblockable; }

	// Bu etkinleşmede kılıç birine değdi mi (isabet, blok, parry). Iska = hiç temas yok.
	bool HadContactThisActivation() const { return bHadContact; }

	// Zincirin son adımı oynuyor (bir tık daha zinciri ilerletemez)
	bool IsOnLastStep() const { return ComboIndex + 1 >= GetActiveSteps().Num(); }

	// Açılış vuruşunun hazırlığı (sn): zincirlerin ilk adımlarının en kısası, ilk WeaponTrace'e kadar. Yoksa -1.
	// Kombo adımları önceki vuruşun devamı olduğundan kısa olabilir; adalet kuralı açılışa bakar.
	float GetOpeningWindup() const;

protected:
	// Zincir 1. Boş bırakılamaz.
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TArray<FSLAttackStep> Steps;

	// Ek zincirler. Her yeni saldırı başlangıcında sıradaki zincir oynar:
	// oyuncu sırayla (öğrenilebilir ritim), yapay zekâ rastgele (son kullanılan hariç).
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TArray<FSLComboChain> ExtraChains;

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

	// Hedef ve kilit yokken oyuncu vuruş sırasında yön tuşunun gösterdiği yöne yumuşakça döner.
	// Büyüdükçe daha çabuk döner (yumuşak yaklaşma hızı; 6 ≈ yarım saniyede yerine oturur).
	// Kılıç vurup çekilene kadar sürer; kombo boyunca yön değiştirilebilir.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Magnetism", meta = (ClampMin = "0"))
	float InputTurnSpeed = 6.f;

	// Saniyede en fazla bu kadar döner (derece): ters yöne basınca bile savrulmasın
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Magnetism", meta = (ClampMin = "0"))
	float InputTurnMaxRate = 540.f;

private:
	// Her adım başlarken hedefe göre warp noktasını günceller (hedef yoksa siler)
	void UpdateWarpTarget(const FSLAttackStep& Step);

	// Warp noktasını şu anki hedef konumuna göre yeniden hesaplar (hedef yoksa siler)
	void ApplyWarp(bool bDebug) const;

	// Hazırlık boyunca her karede: hedef hareket ettikçe nokta onu izler. Hedef kaçarsa takip durur.
	void TrackWarpTarget();

	TWeakObjectPtr<AActor> WarpTarget;
	float WarpStopDistance = 110.f;
	FTimerHandle TrackTimer;

	// Hedef ve kilit yokken: vuruş boyunca yön tuşuna doğru yumuşakça dön (dönüşü oyuncu karakteri yapar)
	void BeginInputSteer();
	void StopInputSteer();

	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	FGameplayTag ComboInputTag;
	
	void PlayStep(int32 Index);

	// Şu an oynayan zincirin adımları (0 = Steps, 1.. = ExtraChains)
	const TArray<FSLAttackStep>& GetActiveSteps() const;
	int32 GetChainCount() const { return 1 + ExtraChains.Num(); }
	void PickNextChain();
	int32 ActiveChain = 0;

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
	FDelegateHandle TraceEndedHandle;

	// Tempo: kılıç vurduktan sonra iptal penceresi kendiliğinden açılır (kaçış, sonraki saldırı)
	// Parry: kıvılcım ve keskin metal sesi (Combat Feel -> Parry)
	void PlayParryFeedback(const FHitResult& Hit) const;

	void OpenCancelWindow();
	void CloseCancelWindow();

	// Adımdaki kesik (WeaponTrace) sayısı ve biten kesikler: çok vuruşlu hamlede pencere son kesikte açılır
	static int32 CountWeaponTraces(const UAnimMontage* Montage);
	int32 TracesInStep = 0;
	int32 TracesEnded = 0;
	bool bHadContact = false;
	bool bCancelWindowOpen = false;
	float CancelWindowOpenTime = 0.f;

	// Sonraki kombo adımına geç (tıklama varsa, zincir bitmediyse). Geçtiyse true.
	bool TryAdvanceCombo();

	// Oyuncu: kılıç vurduktan sonra tıklama varsa sonraki adım hemen başlar (paketin geçiş anı beklenmez)
	bool IsPlayerOwned() const;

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
