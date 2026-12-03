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
	// Sets default values for this character's properties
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

	// Etkisiz hasar: canı doğrudan düşürür ve hasar tepkisini çalıştırır (boss bitirici hasarı)
	void ApplyDirectDamage(float Damage, AActor* DamageInstigator);

	// Bitirici: can ne olursa olsun ölür, verilen montajla
	void DieByFinisher(AActor* Killer, UAnimMontage* VictimMontage);

	// Bitirici uygulanırsa hangi tür olur: yerde = Lying, ayakta = Standing, ölü = None
	ESLFinisherPose GetFinisherPose() const;

	// Bu saldırgandan gelen vuruşu önden blokluyor mu (gard kırılsa bile hasar geçmez)
	bool IsBlockingAgainst(const AActor* Attacker) const;

	float GetHealth() const;
	float GetMaxHealth() const;

	// Odak ekle (yalnızca oyuncu): vuruş, gard kırma, parry
	void AddFocus(float Amount);

	// Saldırısı savuşturuldu. Gard barı olan (düşman): saldırısı kesilir, kısa geri seker, gardı ParryGuardDamage
	// kadar düşer; gard biterse büyük sendeleme. Olmayan (oyuncu): sendeler. Gard kırıldıysa true.
	bool ReceiveParried(AActor* Parrier);

	// Atılırken (dokunulmazken) bir saldırı değdi: tam zamanında kaçıldı. Oyuncu arkaya geçer.
	virtual void OnAttackEvaded(AActor* Attacker) {}

	// Kök hareketiyle bu noktadan uzağa kısa itme (blok, parry geri sekmesi)
	void ApplyPushback(const FVector& FromLocation, float Distance);

	// Focus harcandı: kendiliğinden dolma bir süre bekler
	void MarkFocusSpent();
	float GetLastFocusSpendTime() const { return LastFocusSpendTime; }
	
	void ApplyHitStop(float Duration);
	
	ESLHitResult ResolveHit(AActor* Attacker, ESLAttackType Type, bool bUnblockable = false);

	UMotionWarpingComponent* GetMotionWarping() const { return MotionWarping; }

	// Saldırı mıknatısı: bu saldırının yöneleceği hedef (menzil cm, en fazla açı derece). Yoksa nullptr.
	// Oyuncu: kilitli hedef ya da hareket yönündeki düşman. Yapay zekâ ileride kendi hedefini verecek.
	virtual AActor* FindMeleeTarget(float Range, float MaxAngleDegrees) const { return nullptr; }

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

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

	// Gizlenecek kemik önekleri (ör. "weapon_": modelin kendi kınlı kılıcı). Gövde ve takılı parçalarda uygulanır.
	UPROPERTY(EditDefaultsOnly, Category = "Mesh")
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

	UPROPERTY(EditDefaultsOnly, Category = "Block") float GuardDamageLight = 15.f;

	UPROPERTY(EditDefaultsOnly, Category = "Block") float GuardDamageHeavy = 50.f;

	// Son bloklanan darbeden bu kadar saniye sonra denge dolmaya başlar
	UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0")) float GuardRegenDelay = 3.f;

	// Saniyede dolan denge
	UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0")) float GuardRegenRate = 20.f;

	// Gard kırılınca bu kadar saniye savunmasız kalır (State.Staggered). Animasyondan bağımsız:
	// sendeleme animasyonu bitse de karakter bu süre boyunca saldıramaz ve bloklayamaz.
	UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0")) float StaggerDuration = 1.5f;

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
	void BeginStaggerWindow();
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

	// Ölüm montajı bitmeye başladı: son pozda kal
	void OnDeathMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted);
};
