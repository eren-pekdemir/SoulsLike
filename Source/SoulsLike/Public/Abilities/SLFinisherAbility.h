// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Combat/SLCombatTypes.h"
#include "SLFinisherAbility.generated.h"

class ASLCharacterBase;
class UAbilitySystemComponent;
class ACameraActor;

// Bir bitirici çifti: saldıranın ve kurbanın montajı, hangi duruşa uygulandığı, hizalaması
USTRUCT(BlueprintType)
struct FSLFinisherEntry
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimMontage> AttackerMontage;

	// "Enable Auto Blend Out" kapalı olmalı, yoksa ölü ayağa kalkar
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimMontage> VictimMontage;

	// Standing: sendeleyen ve canı eşiğin altında. Lying: sırtüstü yerde.
	UPROPERTY(EditDefaultsOnly)
	ESLFinisherPose Pose = ESLFinisherPose::Standing;

	// Saldıran, kurbanın önünde bu kadar uzakta durur (cm)
	UPROPERTY(EditDefaultsOnly)
	float Distance = 100.f;

	// Saldıranın açısını ince ayarla (derece)
	UPROPERTY(EditDefaultsOnly)
	float AttackerYawOffset = 0.f;

	// Kılıcın kurbana değdiği an (sn): ağır çekim burada başlar
	UPROPERTY(EditDefaultsOnly)
	float ImpactTime = 1.f;
};

/**
 * Bitirici: tuşla değil, saldırı yeteneği tarafından kendiliğinden tetiklenir (Event.Finisher, hedef Target'ta).
 *  - Yerde yatan düşmana ağır saldırı başlatılırsa: yer bitiricisi (Lying)
 *  - Vuruş öldürücüyse: kurbanın duruşuna göre (Standing / Lying)
 * Kurbanın duruşuna uyan girişlerden birini rastgele seçer, iki karakteri hizalar, çift montajı oynatır.
 * Meşgul kontrolü yok (UGameplayAbility'den türer): saldırının ortasında başlayıp onu keser.
 */
UCLASS()
class SOULSLIKE_API USLFinisherAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	USLFinisherAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility, bool bWasCancelled) override;

	// Bu karaktere verilmiş bitirici yeteneği (ayarları okumak için), yoksa nullptr
	static const USLFinisherAbility* FindOn(const UAbilitySystemComponent* ASC);

	// Bitiriciyi başlatır; başladıysa true
	static bool Trigger(UAbilitySystemComponent* ASC, AActor* Attacker, AActor* Victim);

	// Bu duruşa uyan, montajları tam bir giriş var mı
	bool HasEntryFor(ESLFinisherPose Pose) const;

	// Saldıranın önünde, menzilde, yerde yatan en yakın düşman
	AActor* FindGroundTarget(const AActor* Attacker) const;

	// Öldürücü vuruş bitiriciye dönüşsün mü: şans, son düşman, bekleme süresi
	bool RollLethalFinisher(const AActor* Attacker, const AActor* Victim, bool bHeavyHit) const;

	// Kurbandan başka, menzil içinde yaşayan düşman var mı
	bool IsLastEnemy(const AActor* Attacker, const AActor* Victim) const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Finisher")
	TArray<FSLFinisherEntry> Finishers;

	// Öldürücü hafif vuruşun bitiriciye dönüşme olasılığı
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Lethal", meta = (ClampMin = "0", ClampMax = "1"))
	float LethalFinisherChance = 0.3f;

	// Öldürücü ağır vuruşun bitiriciye dönüşme olasılığı
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Lethal", meta = (ClampMin = "0", ClampMax = "1"))
	float HeavyLethalFinisherChance = 0.6f;

	// Son bitiriciden sonra bu kadar saniye öldürücü vuruş bitiriciye dönüşmez
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Lethal", meta = (ClampMin = "0"))
	float LethalFinisherCooldown = 15.f;

	// Çevrede kalan son düşmansa bitirici kesin (bekleme süresi de yok sayılır)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Lethal")
	bool bAlwaysFinishLastEnemy = true;

	// "Son düşman" bu yarıçapta aranır (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Lethal", meta = (ClampMin = "0"))
	float LastEnemyRadius = 1500.f;

	// Yer bitiricisi: ağır saldırı başlarken bu menzilde yerde yatan düşman aranır (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher", meta = (ClampMin = "0"))
	float GroundFinisherRange = 200.f;

	// Hedef bu açının içinde olmalı (1 = tam önde, 0 = yan)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher", meta = (ClampMin = "-1", ClampMax = "1"))
	float GroundFinisherMinFacingDot = 0.3f;

	// Hizalama ışınlama yerine bu sürede yumuşakça yapılır (0 = anında)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher", meta = (ClampMin = "0"))
	float AlignDuration = 0.2f;

	// --- Sinematik kamera (yalnızca oyuncu bitirici yaparken) ---
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera")
	bool bUseCinematicCamera = true;

	// İki karakterin ortasından yana doğru uzaklık (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera", meta = (ClampMin = "50"))
	float CameraDistance = 260.f;

	// Saldıranın kapsül merkezinden yükseklik (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera")
	float CameraHeight = 40.f;

	// Odak saldırana doğru kaysın (0 = tam ortada, 1 = saldıranın üstünde)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float CameraTowardAttacker = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera", meta = (ClampMin = "10", ClampMax = "120"))
	float CameraFOV = 65.f;

	// Kameraya geçiş: kısa tutulursa hizalamadaki kayma görünmez
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera", meta = (ClampMin = "0"))
	float CameraBlendIn = 0.15f;

	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera", meta = (ClampMin = "0"))
	float CameraBlendOut = 0.5f;

	// --- Ağır çekim (kılıcın değdiği an) ---
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|SlowMotion")
	bool bSlowMotionOnLastEnemy = true;

	UPROPERTY(EditDefaultsOnly, Category = "Finisher|SlowMotion")
	bool bSlowMotionAlways = false;

	UPROPERTY(EditDefaultsOnly, Category = "Finisher|SlowMotion", meta = (ClampMin = "0.05", ClampMax = "1"))
	float SlowMotionDilation = 0.3f;

	// Gerçek zamanda süre (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|SlowMotion", meta = (ClampMin = "0"))
	float SlowMotionDuration = 0.45f;

private:
	UFUNCTION() void OnMontageCompleted();
	UFUNCTION() void OnMontageInterrupted();

	const FSLFinisherEntry* PickFinisher(ESLFinisherPose Pose) const;

	// Hedef konum/dönüşü hesaplar ve yumuşak hizalamayı başlatır
	void BeginAlign(AActor* Attacker, AActor* Victim, const FSLFinisherEntry& Entry);
	void TickAlign();
	void StopAlign();

	void BeginCinematic(AActor* Attacker, AActor* Victim, const FSLFinisherEntry& Entry, bool bSlowMotion);
	void EndCinematic();
	FTransform ComputeCameraTransform(const AActor* Attacker, const AActor* Victim) const;
	void StartSlowMotion();
	void StopSlowMotion();

	TWeakObjectPtr<ACameraActor> CinematicCamera;
	FTimerHandle SlowMotionStartTimer;
	FTimerHandle SlowMotionStopTimer;
	bool bInputLocked = false;

	struct FAlignState
	{
		TWeakObjectPtr<AActor> Attacker;
		TWeakObjectPtr<AActor> Victim;
		FTransform AttackerFrom;
		FTransform AttackerTo;
		FQuat VictimFrom = FQuat::Identity;
		FQuat VictimTo = FQuat::Identity;
		bool bRotateVictim = false;
		float StartTime = 0.f;
	};
	FAlignState AlignState;
	FTimerHandle AlignTimer;
	FTimerHandle BossImpactTimer;
	// Ölümcül olmayan infazdaki boss: montaj bitene kadar State.BeingExecuted taşır
	TWeakObjectPtr<ASLCharacterBase> HeldBoss;

	// Bu karakterin son bitirici zamanı (yetenek örneğinde tutulur)
	float LastFinisherTime = -1000.f;
};
