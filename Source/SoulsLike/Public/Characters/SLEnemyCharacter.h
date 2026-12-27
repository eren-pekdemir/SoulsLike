// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SLCharacterBase.h"
#include "Combat/SLLockOnTargetInterface.h"
#include "SLEnemyCharacter.generated.h"

class UStateTree;
class USLEnemyBrainComponent;
class UWidgetComponent;
class USLVoiceSet;
class USLEffectTheme;
class USoundBase;

UCLASS()
class SOULSLIKE_API ASLEnemyCharacter : public ASLCharacterBase, public ISLLockOnTargetInterface
{
	GENERATED_BODY()

public:
	ASLEnemyCharacter();

	UStateTree* GetStateTree() const { return BehaviorStateTree; }

	// Hedef varken: hareket yönüne değil kontrol yönüne (hedefe) döner, strafe animasyonu oynar
	void SetCombatFacing(bool bInCombat);

	virtual bool IsStrafing() const override { return bCombatFacing; }

	// Saldırı mıknatısı: yapay zekânın hedefi (oyuncu), menzildeyse. Düşman zaten ona bakar, açı kontrolü yok.
	virtual AActor* FindMeleeTarget(float Range, float MaxAngleDegrees) const override;

	USLEnemyBrainComponent* GetBrain() const { return Brain; }

	virtual FVector GetDodgeInput() const override { return PendingDodgeDirection; }

	// Beyin kaçmadan hemen önce yönü verir (dünya, yatay)
	void SetDodgeDirection(const FVector& Direction) { PendingDodgeDirection = Direction.GetSafeNormal2D(); }

	virtual bool HasHyperArmor() const override { return bHyperArmor; }

	// Boss: bitirici öldürmez, MaxHealth'in bu oranı kadar hasar verir (0 = normal düşman)
	bool IsBoss() const { return BossFinisherDamageFraction > 0.f; }

	// Bu düşmanın kendi sesleri; yoksa genel ayarlar
	virtual const USLVoiceSet* GetVoiceSet() const override { return VoiceSet; }
	// Bu düşmanın efekt rengi; yoksa genel ayarlar
	virtual const USLEffectTheme* GetEffectTheme() const override { return EffectTheme; }
	float GetBossFinisherDamageFraction() const { return BossFinisherDamageFraction; }
	const FText& GetBossName() const { return BossName; }

	// Boss müziği: bu fazın parçasını çalar (aynıysa sürer). Parça yoksa bir şey yapmaz.
	void PlayPhaseMusic(int32 Phase) const;

	// Giriş sahnesi: boss kılıcını çeker (yoksa giriş yok); kartta adın altında unvan
	UAnimMontage* GetIntroMontage() const { return IntroMontage; }
	const FText& GetBossSubtitle() const { return BossSubtitle; }

	virtual float GetAttackRateScale() const override;
	virtual float GetHealthFloor() const override;
	virtual bool CanBeKnockedDown() const override { return false; }

	// Toparlanma beklemesinde uzak duruyor: oyuncu buna atılma kesiğiyle atlamaz
	bool IsKeepingDistance() const;

protected:
	virtual void OnExhaustionRecovered() override;

public:

protected:
	// Savaş kararları: saldırı listesi, kişilik, bekleme süreleri
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI")
	TObjectPtr<USLEnemyBrainComponent> Brain;

	// Kafanın üstünde can ve denge barı (ekran uzayında, kilitliyken ya da dövüşürken görünür)
	UPROPERTY(VisibleAnywhere, Category = "UI")
	TObjectPtr<UWidgetComponent> StatusWidget;

	// Göğüste kilit göstergesi (GetLockOnLocation ile aynı yükseklik)
	UPROPERTY(VisibleAnywhere, Category = "UI")
	TObjectPtr<UWidgetComponent> LockDotWidget;

	// Bu düşmanın davranışı (StateTree, şema: StateTree AI Component). Boss kendi ağacını kullanır.
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	TObjectPtr<UStateTree> BehaviorStateTree;

	// Savaşta yürüme hızı (strafe); savaş dışı hız karakterin varsayılan MaxWalkSpeed'i
	UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "0"))
	float CombatWalkSpeed = 160.f;   // strafe blend space'indeki yürüme hızı (~150-164)

	bool bCombatFacing = false;
	FVector PendingDodgeDirection = FVector::ZeroVector;
	float DefaultWalkSpeed = 0.f;

	virtual void BeginPlay() override;

	// Ölünce yapay zekâyı da kapat (StateTree, odak, jeton, beyin)
	virtual void Die(AActor* Killer, UAnimMontage* OverrideMontage = nullptr) override;
	
	FVector GetLockOnLocation() const override;
	
	bool IsLockOnAllowed() const override;

	// Yapay zekâ gelene kadar test için: düşman oyun başında bloğa girer ve hiç bırakmaz
	UPROPERTY(EditAnywhere, Category = "Debug")
	bool bDebugAlwaysBlock = false;

	// Süper zırh: vuruşla irkilmez; yalnızca parry, gard kırılması ya da açılış penceresi durdurur
	UPROPERTY(EditDefaultsOnly, Category = "Boss")
	bool bHyperArmor = false;

	UPROPERTY(EditDefaultsOnly, Category = "Boss", meta = (ClampMin = "0", ClampMax = "1"))
	float BossFinisherDamageFraction = 0.f;

	// Boss barında görünen ad
	UPROPERTY(EditDefaultsOnly, Category = "Boss")
	FText BossName;

	// Giriş sahnesinde ad kartının altındaki unvan
	UPROPERTY(EditDefaultsOnly, Category = "Boss")
	FText BossSubtitle;

	// Giriş sahnesinde oynar (kılıç çekme); boşsa giriş sahnesi yok
	UPROPERTY(EditDefaultsOnly, Category = "Boss")
	TObjectPtr<UAnimMontage> IntroMontage;

	// Faz parçaları: [0] faz 1, [1] faz 2 (liste kısaysa son parça sürer). Boşsa müzik yok.
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Music")
	TArray<TSoftObjectPtr<USoundBase>> PhaseMusic;

	// Boss ölünce müzik söner, bu vurgu çalar
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Music")
	TSoftObjectPtr<USoundBase> DefeatStinger;

	// Efor / acı / ölüm sesleri (boş tür genel ayarlara düşer)
	UPROPERTY(EditDefaultsOnly, Category = "Voice")
	TObjectPtr<USLVoiceSet> VoiceSet;

	// Kılıç izi ve vuruş efekti (boş alan genel ayarlara düşer)
	UPROPERTY(EditDefaultsOnly, Category = "Effects")
	TObjectPtr<USLEffectTheme> EffectTheme;

private:
	void DebugReblock();

};
