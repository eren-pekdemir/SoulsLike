// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "GameFramework/Character.h"
#include "Combat/SLCombatTypes.h"
#include "SLCharacterBase.generated.h"


class USLAttributeSet;
class UGameplayAbility;
class UGameplayEffect;
class USLCombatComponent;
class UMotionWarpingComponent;
class UBlendSpace;

UCLASS(Abstract)
class SOULSLIKE_API ASLCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	const TArray<TSubclassOf<UGameplayAbility>>& GetStartupAbilities() const { return StartupAbilities; }

	ASLCharacterBase();
	
	virtual bool IsStrafing() const { return false; }

	UBlendSpace* GetFreeBlendSpace() const { return FreeBlendSpace; }
	UBlendSpace* GetStrafeBlendSpace() const { return StrafeBlendSpace; }

	// Kaçışın yönü (dünya). Oyuncu: son yön girdisi. Düşman: beyninin seçtiği yön.
	virtual FVector GetDodgeInput() const { return GetLastMovementInputVector(); }

	// Bloklarken önden gelen hafif saldırıyı savuşturma olasılığı (düşman kişiliği verir)
	void SetParryChance(float Chance) { ParryChance = FMath::Clamp(Chance, 0.f, 1.f); }
	
	UStaticMeshComponent* GetWeaponMesh() const { return WeaponMesh; }
	
	virtual void HandleDamage(float Damage, AActor* DamageInstigator);
	bool IsDead() const;

	// Açıksa vuruşlar can ve gard yer ama vurulma tepkisi (irkilme) oynamaz (boss)
	virtual bool HasHyperArmor() const { return false; }

	// Süper zırhlı ve saldırıyor (hazırlık dahil): vuruş onu itmez, dondurmaz; skili bozulmaz
	bool IsArmoredMidAttack() const;

	// Saldırı montajlarının hız çarpanı (boss 2. fazda hızlanır)
	virtual float GetAttackRateScale() const { return 1.f; }

	// Can bunun altına inmez (boss faz 2'yi görmeden ölmesin); 0 = ölebilir
	virtual float GetHealthFloor() const { return 0.f; }

	// Sendeleyene ağır vuruş yere düşürür mü (düşmanlar düşmez)
	virtual bool CanBeKnockedDown() const { return true; }

	// Kendi sesleri (saldırı/acı/ölüm) ve efekt teması (kılıç izi, vuruş efekti); yoksa genel ayarlar
	virtual const class USLVoiceSet* GetVoiceSet() const { return nullptr; }
	virtual const class USLEffectTheme* GetEffectTheme() const { return nullptr; }

	// Etkisiz hasar: canı doğrudan düşürür ve hasar tepkisini çalıştırır (boss bitirici hasarı)
	void ApplyDirectDamage(float Damage, AActor* DamageInstigator);

	// Bitirici: can ne olursa olsun ölür, verilen montajla
	void DieByFinisher(AActor* Killer, UAnimMontage* VictimMontage);

	// Bitirici uygulanırsa hangi tür olur: yerde = Lying, ayakta = Standing, ölü = None
	ESLFinisherPose GetFinisherPose() const;

	// Bu saldırgandan gelen vuruşu önden blokluyor mu (gard kırılsa bile hasar geçmez)
	bool IsBlockingAgainst(const AActor* Attacker) const;

	// Kumaş (pelerin) simülasyonu: alıştırma kuklasına vururken gerekmez (galeride 21 simülasyon kareyi öldürür)
	static bool SimulatesClothAgainst(const AActor* Target);

	// Gövde ve takılı parçaların kumaş simülasyonunu açar/kapatır (kapalıyken kumaş animasyonla oynar)
	void SetClothSimulated(bool bSimulate);

	// Gard barı (Sha-Chi) var mı ve kendiliğinden dolar mı (PBZ: dolmaz, yalnızca kırılınca tazelenir)
	bool UsesGuardBar() const { return bUseGuardBar; }
	bool RegeneratesGuard() const;

	// Gardı Amount kadar eritir (blok ya da parry yiyen saldıran); biterse gard kırılır. Kırıldıysa true.
	bool DrainGuard(float Amount, AActor* Source);

	// Tükenme (Sha Chi 0): gard sıfırdan dolarken sendeler, dolunca biter. Zamanlayıcı her aralıkta ilerletir.
	static float ExhaustRefillPerSecond(float MaxGuard, float RefillTime);
	bool IsExhausted() const { return bExhausted; }
	void AdvanceExhaustion(float DeltaSeconds);

	// Tükenmeyi hemen bitirir: Sha Chi dolar, sendeleme kalkar (infazdan sonra). Tükenmemişse bir şey yapmaz.
	void EndExhaustion();

	// Sersemliği ve tükenmeyi hemen bitirir (boss faz geçişi o an başlasın diye)
	void ClearStaggerAndExhaustion();

	float GetHealth() const;
	float GetMaxHealth() const;

	// Odak ekle (yalnızca oyuncu): vuruş, gard kırma, parry
	void AddFocus(float Amount);

	// Saldırısı savuşturuldu. Gard barı olan (düşman): saldırısı kesilir, kısa geri seker, gardı ParryGuardDamage
	// kadar düşer; gard biterse büyük sendeleme. Olmayan (oyuncu): sendeler. Gard kırıldıysa true.
	bool ReceiveParried(AActor* Parrier, ESLAttackColor Color = ESLAttackColor::None);

	// Atılırken (dokunulmazken) bir saldırı değdi: tam zamanında kaçıldı. Oyuncu arkaya geçer.
	virtual void OnAttackEvaded(AActor* Attacker) {}

	// Kök hareketiyle bu noktadan uzağa kısa itme (blok, parry geri sekmesi)
	void ApplyPushback(const FVector& FromLocation, float Distance);

	// Focus harcandı: kendiliğinden dolma bir süre bekler
	void MarkFocusSpent();
	float GetLastFocusSpendTime() const { return LastFocusSpendTime; }
	
	void ApplyHitStop(float Duration);

	virtual void Landed(const FHitResult& Hit) override;
	
	ESLHitResult ResolveHit(AActor* Attacker, ESLAttackType Type, bool bUnblockable = false, ESLAttackColor Color = ESLAttackColor::None);

	// Kırmızı saldırısından tam zamanında kaçıldı: Sha Chi erir, kısa sendeler
	void ReceiveEvaded(AActor* Evader);

	// Oyuncu kırmızı saldırımızı blokladı: saldırı kesilir, Sha Chi erir, uzunca sendeler (vurma fırsatı)
	void ReceiveRedBlocked(AActor* Blocker);

	// Oyuncunun bloklanmayan vuruşu gard barlı düşmanın Sha Chi'sini aşındırır
	void ChipGuardOnHit(AActor* Attacker, ESLAttackType Type);

	// Hasar alınca hangi tepki: yerdeyken yok, sendeliyken (hyper armor olsa da) sendeleme tepkisi tekrar
	static ESLHitReaction PickHitReaction(bool bStaggered, bool bDown, bool bHyperArmor);

	// Vurulanın geri kayma mesafesi (cm)
	static float HitKnockback(ESLAttackType Type, bool bStaggered, const class USLCombatFeelSettings* Feel);

	UMotionWarpingComponent* GetMotionWarping() const { return MotionWarping; }

	// Saldırı mıknatısı: bu saldırının yöneleceği hedef (menzil cm, en fazla açı derece). Yoksa nullptr.
	// Oyuncu: kilitli hedef ya da hareket yönündeki düşman. Yapay zekâ ileride kendi hedefini verecek.
	virtual AActor* FindMeleeTarget(float Range, float MaxAngleDegrees) const { return nullptr; }

protected:
	virtual void BeginPlay() override;

	// Tükenme bitti, Sha Chi doldu (düşman burada hemen saldırmak yerine geri çekilir)
	virtual void OnExhaustionRecovered() {}

	virtual void OnConstruction(const FTransform& Transform) override;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USLAttributeSet> Attributes;
	
	// Yürüme blend space'leri (boş = ABP'deki varsayılan). Silah duruşuna göre: oyuncu tek el.
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UBlendSpace> FreeBlendSpace;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UBlendSpace> StrafeBlendSpace;

	// Başlangıç canı (Health ve MaxHealth)
	UPROPERTY(EditDefaultsOnly, Category = "Health", meta = (ClampMin = "1"))
	float StartingHealth = 100.f;

	// Başlangıç Sha Chi'si (Guard ve MaxGuard): büyüdükçe daha geç kırılır
	UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "1"))
	float StartingGuard = 100.f;

	// Gizlenecek kemik önekleri (ör. "weapon_": modelin kendi kınlı kılıcı). Gövde ve takılı parçalarda uygulanır.
	UPROPERTY(EditAnywhere, Category = "Mesh")
	TArray<FString> HiddenBonePrefixes;

	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;
	
	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TArray<TSubclassOf<UGameplayEffect>> StartupEffects;
	
	UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USLCombatComponent> Combat;

	// Saldırıların kök hareketini hedefe büker (montajdaki Motion Warping penceresi)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UMotionWarpingComponent> MotionWarping;
	
	// OverrideMontage verilirse yönlü ölüm montajı yerine o oynar (bitirici)
	virtual void Die(AActor* Killer, UAnimMontage* OverrideMontage = nullptr);
	
	// Ölüm montajları, saldıranın yönüne göre ("Önde" = saldıran karşıda)
	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> DeathFrontMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> DeathBackMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> DeathLeftMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> DeathRightMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Block") float BlockCostLight = 15.f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Block") float BlockCostHeavy = 35.f;

	// Açıksa blok Stamina yerine Guard (denge) harcar: düşmanlar
	UPROPERTY(EditDefaultsOnly, Category = "Block") bool bUseGuardBar = false;

	// Açıksa blok Focus harcar (oyuncu, Sha-Chi gibi). bUseGuardBar'dan sonra bakılır.
	UPROPERTY(EditDefaultsOnly, Category = "Block") bool bBlockUsesFocus = false;

	float LastFocusSpendTime = -100.f;

	// Son bloklanan darbeden bu kadar saniye sonra denge dolmaya başlar
	UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0")) float GuardRegenDelay = 3.f;

	// Kapalıysa (varsayılan, PBZ) gard kendiliğinden hiç dolmaz
	UPROPERTY(EditDefaultsOnly, Category = "Block") bool bGuardRegenerates = false;

	// Saniyede dolan denge
	UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0")) float GuardRegenRate = 20.f;

	// Gard kırılınca bu kadar saniye savunmasız kalır (State.Staggered). Animasyondan bağımsız:
	// sendeleme animasyonu bitse de karakter bu süre boyunca saldıramaz ve bloklayamaz.
	UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0")) float StaggerDuration = 1.5f;

	// Sha Chi kırılınca (tükenme başı) oynayan uzun sersemleme. Boşsa yalnızca sendeleme tepkisi.
	UPROPERTY(EditDefaultsOnly, Category = "Block") TObjectPtr<UAnimMontage> ExhaustMontage;

	// Bloklarken önden gelen hafif saldırıyı bu olasılıkla savuşturur (düşman; oyuncu zamanlamayla yapar)
	UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0", ClampMax = "1")) float ParryChance = 0.f;


	void ApplyEffectToSelf(TSubclassOf<UGameplayEffect> EffectClass);

private:
	FTimerHandle HitStopTimer;

	// Denge dolumu: GE yerine düz bir zamanlayıcı, vurulma anı zaman damgasıyla
	FTimerHandle GuardRegenTimer;
	float LastGuardHitTime = -1000.f;
	static constexpr float GuardRegenInterval = 0.1f;
	void TickGuardRegen();

	FTimerHandle StaggerTimer;
	FTimerHandle ExhaustTimer;
	bool bExhausted = false;
	void BeginExhaustion(AActor* Source);
	// Kırılma anı: ağır çekim, flaş, kırılma sesi, inleme, titreşim, sersemleme montajı
	void PlayBreakMoment(AActor* Source);
	// Duration <= 0: StaggerDuration
	void BeginStaggerWindow(float Duration = -1.f);
	void EndStaggerWindow();

	// Blok kaynağını (Guard ya da Stamina) düşürür, kalan değeri döner
	float SpendBlockResource(ESLAttackType Type);
	void SendEventToSelf(FGameplayTag EventTag, AActor* EventInstigator);

	// Gard kırıldı: büyük sendeleme penceresi (blokta ya da parry sonrası)
	void BreakGuard(AActor* Attacker);

	// Gövdeye takılı iskelet mesh parçalarını (kafa vb.) gövdenin pozuna bağlar
	void LinkMeshParts();

	// HiddenBonePrefixes ile eşleşen kemikleri gövdede gizler
	void HidePrefixedBones();

	// Tükenme durumunu kapatır (sayaç ve sendeleme tag'i); Sha Chi'ye dokunmaz
	void StopExhaustion();

	// Ceset yerde donar; havada ölen önce yere düşer (Landed bitirir)
	void SettleCorpse();

	// Ölüm montajı bitmeye başladı: son pozda kal
	void OnDeathMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted);
};
