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

	// Kılıç gövdenin bir yanından geçiyorsa hedef o yanda kalsın (cm; + = hedef sağda, - = solda)
	UPROPERTY(EditAnywhere, Category = "Magnetism") float WarpSideOffset = 0.f;

	// Hedef zaten menzildeyken de en az bu kadar ilerler (cm; 0 = yerinde döner). Hedefin önünde durur.
	UPROPERTY(EditAnywhere, Category = "Magnetism") float WarpMinAdvance = 0.f;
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
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0.5", ClampMax = "3"))
	float PlayRate = 1.f;

	// Kaçışın içinden başlayabilir (atılma saldırısı). Başlarsa kaçışı keser.
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	bool bCanInterruptDodge = false;

	virtual bool CanInterruptDodge() const override { return bCanInterruptDodge; }

	// Bu saldırı isabet edince sahibine Focus kazandırır mı (özel hamleler kazandırmaz)
	virtual bool GrantsFocus() const { return true; }

	// İptal penceresi ilk kesikten sonra mı açılsın (tempo), yoksa adımın son kesiğinden sonra mı (özel hamleler)
	virtual bool OpensCancelWindowEarly() const { return !bCancelAfterLastSwing; }

	// Ağır saldırı başlarken önündeki yerdeki/tükenmiş düşmana bitirici (infaz) açabilir mi.
	// Öldürücü vuruşun bitiricisi bundan bağımsızdır.
	virtual bool OpensWithFinisher() const { return true; }

	// Çok kesikli tek hamle (atılma kesiği: kesik, takla, kesik): iptal yalnızca son kesikten sonra açılır
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	bool bCancelAfterLastSwing = false;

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

	// Savuşturulursa savuşturana otomatik karşı saldırı verir (Event.ParryCounter)
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	bool bGrantsParryCounter = false;

	bool GrantsParryCounter() const { return bGrantsParryCounter; }

	// Son vuruşun rengi (mavi/kırmızı); öteki vuruşlar hep renksiz
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	ESLAttackColor AttackColor = ESLAttackColor::None;

	// Event.Attack.Flash geldiğinde parlamaya ek kısa ağır çekim
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	bool bFlashSlowMo = false;

	// Saldırı dizisi aynı yeteneği başka renkte kullanabilir; yetenek bitince temizlenir
	// Yalnızca başlamadan verilir: süren saldırının rengi sonraki halka yüzünden değişmez
	void SetColorOverride(ESLAttackColor Color)
	{
		if (IsActive()) return;
		ColorOverride = Color;
		bHasColorOverride = true;
	}
	void ClearColorOverride() { bHasColorOverride = false; }
	ESLAttackColor GetEffectiveColor() const { return bHasColorOverride ? ColorOverride : AttackColor; }

	// Rengi yalnızca son adımın son iz penceresi taşır (tek pencereli saldırıda o pencere)
	static ESLAttackColor HitColor(ESLAttackColor Effective, bool bLastStep, int32 TraceIndex, int32 TracesInStep);

	// Kılıç ilk kez indikten sonra da hedef izlensin mi: çok vuruşlu AI hamlesi son kesiğe kadar izler
	// (döne döne vuran skiller hedefi kaçırmasın). Oyuncu ilk kesikte bırakır (vuruşlar savrulmasın).
	static bool KeepsTrackingAfterWindup(bool bPlayerOwned, int32 TracesInStep);

	// Kırmızı pencere değmeden kapandı: hedef pencere boyunca kaçtı ve yakındaysa kaçış sayılır
	static bool IsRedNearMiss(bool bRed, bool bTargetHit, bool bTargetDodged, float DistanceCm, float RangeCm);

	// Bu adımdaki hasar penceresi sayısı (özel hamleler son kesiği bilmek için)
	int32 GetTracesInStep() const { return TracesInStep; }

	// Öldürücü bitirici için vuruş bloklanmış sayılır mı (kırmızı da bloklayana hasar vermez, gardı kırar)
	static bool IsBlockedForLethal(bool bUnblockable, bool bTargetBlocking);

	// Şu an açık iz penceresinin rengi
	ESLAttackColor GetCurrentHitColor() const;

	// Yeteneğin kendi zinciri (içerik testleri için)
	const TArray<FSLAttackStep>& GetSteps() const { return Steps; }
	// Ek zincirlerin bütün adımları, sırayla (içerik testleri için)
	TArray<FSLAttackStep> GetExtraChainSteps() const;
	// Zincir sayısı ve bir zincirin adımları (0 = Steps)
	int32 GetChainCountForTest() const { return GetChainCount(); }
	const TArray<FSLAttackStep>& GetChainSteps(int32 Chain) const
	{
		return Chain > 0 && ExtraChains.IsValidIndex(Chain - 1) ? ExtraChains[Chain - 1].Steps : Steps;
	}
	// Sonraki etkinleşmede bu zincir oynar (test ve galeri için; -1 = normal seçim)
	void ForceNextChain(int32 Chain) { ForcedChain = Chain; }

	// Vuruş anına nişan: warp bittikten sonra animasyon PostTranslation (warp sonundaki yüze göre) kadar ilerleyip
	// PostYaw derece dönüyorsa, warp noktası ve yüzü bunları karşılayacak kadar geri alınır. Böylece vuruş anında
	// saldıran, Location'da ve Facing yönüne dönük olur (dönerek vuran ve warp sonrası ilerleyen saldırılar)
	static void CompensatePostWarp(FVector& InOutLocation, FVector& InOutFacing, const FVector& PostTranslation, float PostYaw);

	// Montajda FromTime'dan sonraki ilk kesiğin vuruş anı ve ondan önce biten warp'ın sonu (en fazla vuruş anı)
	static bool FindNextHitTiming(const UAnimMontage* Montage, float FromTime, float& OutWarpEnd, float& OutHitTime);

	// Mıknatısın gideceği yer ve yüz yönü: varınca hedef StopDistance önde, SideOffset sağda (- = solda) kalır.
	// Saldıran hedefle arasındaki çizgide durur, yalnızca yüzü döner (yeniden hesaplanınca kaymaz).
	// Zaten o mesafeden yakınsa yerinde (hedefe doğru birkaç cm).
	static FVector ComputeWarpLocation(const FVector& AvatarLocation, const FVector& TargetLocation,
		float StopDistance, float SideOffset, FVector& OutFacing, float MinAdvance = 0.f);

	float GetMagnetRange() const { return MagnetRange; }

	// Saldırı ipucu (kılıç parıltısı, mavi/kırmızı parlama) adım başında mı oynasın; havadan iniş tepede oynatır
	virtual bool TelegraphsAtStepStart() const { return true; }

	// Saldırı mıknatısının hedef noktası hangi yükseklikte olsun (varsayılan: karakterin şu anki yüksekliği)
	virtual float GetWarpHeight() const;

	// Bu etkinleşmede kılıç birine değdi mi (isabet, blok, parry). Iska = hiç temas yok.
	bool HadContactThisActivation() const { return bHadContact; }

	// Zincirin son adımı oynuyor (bir tık daha zinciri ilerletemez)
	bool IsOnLastStep() const { return ComboIndex + 1 >= GetActiveSteps().Num(); }

	// Açılış vuruşunun hazırlığı (sn): zincirlerin ilk adımlarının en kısası, ilk WeaponTrace'e kadar. Yoksa -1.
	// Kombo adımları önceki vuruşun devamı olduğundan kısa olabilir; adalet kuralı açılışa bakar.
	float GetOpeningWindup() const;
	float EffectivePlayRate() const;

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
	// Bu adımın montajında warp sonundan vuruş anına kadarki kök hareketi (aktöre göre) ve dönüş
	bool GetPostWarpMotion(FVector& OutTranslation, float& OutYaw) const;

	// Her karede: hedef hareket ettikçe (kaçsa da) nokta onu izler. Kesinleşme warp sonunda; kaçış o andan sonra işe yarar.
	void TrackWarpTarget();

	TWeakObjectPtr<AActor> WarpTarget;
	float WarpStopDistance = 110.f;
	float WarpSideOffset = 0.f;
	float WarpMinAdvance = 0.f;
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
	int32 ForcedChain = INDEX_NONE;

	UFUNCTION() void OnComboInput(FGameplayEventData Payload);
	UFUNCTION() void OnHandoff(FGameplayEventData Payload);
	UFUNCTION() void OnAttackFlash(FGameplayEventData Payload);
	UFUNCTION() void OnMontageFinished();

	// --- İsabet (SLMeleeAttackHit.cpp): kılıç değdi, sonucu vurulan taraf belirler, her sonucun kendi tepkisi var
	struct FHitContext;
	void OnWeaponHit(AActor* Target, const FHitResult& Hit);
	void GrantHitFocus(const FHitContext& Context, ESLHitResult Result) const;
	void OnHitBlocked(const FHitContext& Context);
	void OnHitParried(const FHitContext& Context);
	void OnHitBrokeGuard(const FHitContext& Context);
	void OnHitLanded(const FHitContext& Context, ESLHitResult Result);
	void PlayLandedFeedback(const FHitContext& Context, ESLHitResult Result) const;
	void PushLandedVictim(const FHitContext& Context) const;

	// Ağır saldırı başlarken önünde yerde yatan ya da Sha Chi'si tükenmiş düşman varsa bitirici açar (açtıysa true)
	bool TryOpeningFinisher();
	// Öldürecek vuruş bitiriciye dönüşür (dönüştüyse true)
	bool TryLethalFinisher(ASLCharacterBase* Victim);
	static void ShakePlayerCameras(TSubclassOf<UCameraShakeBase> Shake, float Scale,
		std::initializer_list<const ASLCharacterBase*> Characters);
	FDelegateHandle WeaponHitHandle;
	FDelegateHandle TraceEndedHandle;

	// Parry: kıvılcım, şok dalgası halkası, keskin metal sesi ve parlak çınlama (Combat Feel -> Parry)
	void PlayParryFeedback(const FHitResult& Hit);

	// Blok ve gard kırılması: boğuk metal çınlaması (Combat Feel -> Block)
	void PlayBlockFeedback(const FHitResult& Hit);

	// Boss'un ağır saldırısı temas etti: savunanın ayağının dibinde yer efekti (Combat Feel -> Boss)
	void PlayHeavyGround(const ASLCharacterBase* Defender) const;

	// Çınlamalar üst üste aynı gelmesin
	int32 LastParryClang = INDEX_NONE;
	int32 LastBlockClang = INDEX_NONE;

	// Tempo: kılıç vurduktan sonra iptal penceresi kendiliğinden açılır (kaçış, sonraki saldırı)
	void OpenCancelWindow();
	// Düşmanın kırmızısı kimseye değmeden bitti: yakında kaçan oyuncuya kaçış ödülü
	void CheckRedNearMiss();
	void CloseCancelWindow();

	// Adımdaki kesik (WeaponTrace) sayısı ve biten kesikler: çok vuruşlu hamlede pencere son kesikte açılır
	static int32 CountWeaponTraces(const UAnimMontage* Montage);
	int32 TracesInStep = 0;
	int32 TracesEnded = 0;

	ESLAttackColor ColorOverride = ESLAttackColor::None;
	bool bHasColorOverride = false;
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
	void OnWindupElapsed();
	void EndWindup();
	FGameplayTag GetWindupTag() const;

	// Montajda kılıcın vurmaya başladığı an (sn, oynatma hızı hesaba katılmış). Yoksa -1.
	static float FindFirstHitTime(const UAnimMontage* Montage);

	FTimerHandle WindupTimer;

	UPROPERTY() TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	int32 ComboIndex = 0;
	bool bNextQueued = false;
};
