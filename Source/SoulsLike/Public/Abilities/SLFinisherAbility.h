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
	UPROPERTY(EditAnywhere)
	float Distance = 100.f;

	// Saldıranın açısını ince ayarla (derece)
	UPROPERTY(EditAnywhere)
	float AttackerYawOffset = 0.f;

	// Saldıranı kurbanın sağına (+) / soluna (-) kaydır (cm): kılıç gövdeye tam girsin
	UPROPERTY(EditAnywhere)
	float SideOffset = 0.f;

	// Kılıcın kurbana değdiği an (sn): ağır çekim burada başlar
	UPROPERTY(EditAnywhere)
	float ImpactTime = 1.f;

	// Boss infazı (ölümcül değil): kurbanın ölmeyen montajı (ör. Fatal_Hit_N, _Die olmayan).
	// Boşsa boss yerinde sendelemeye devam eder. Boss infazında bunu taşıyan girişler önce seçilir.
	// EditAnywhere: içerik betiği (Python) yapı içindeki alanı ancak böyle yazabilir
	UPROPERTY(EditAnywhere)
	TObjectPtr<UAnimMontage> BossVictimMontage;

	// Kamerayı elle yerleştir: açıksa otomatik kamera yerine aşağıdaki değerler kullanılır.
	// Değerler saldıranın son duruşuna göre (cm): X ileri (kurbana doğru), Y sağ, Z yukarı (ayak hizası değil, kapsül merkezi).
	// Oyunda "SL.FinisherCam.Capture" komutu o anki kamerayı bu biçimde yazar.
	UPROPERTY(EditAnywhere, Category = "Camera")
	bool bCustomCamera = false;

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (EditCondition = "bCustomCamera"))
	FVector CameraLocation = FVector(40.f, 230.f, 20.f);

	// Kameranın baktığı nokta (aynı yerel eksenlerde)
	UPROPERTY(EditAnywhere, Category = "Camera", meta = (EditCondition = "bCustomCamera"))
	FVector CameraLookAt = FVector(70.f, 0.f, 20.f);

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (EditCondition = "bCustomCamera", ClampMin = "10", ClampMax = "120"))
	float CameraFOV = 50.f;

	// Kamera bu kadar (cm) bakış noktasına süzülür (0 = sabit)
	UPROPERTY(EditAnywhere, Category = "Camera", meta = (EditCondition = "bCustomCamera", ClampMin = "0"))
	float CameraPushIn = 40.f;

	// Bu duruştaki kurbana oynanabilir mi (iki montaj da atanmış olmalı)
	bool Fits(ESLFinisherPose VictimPose) const { return Pose == VictimPose && AttackerMontage && VictimMontage; }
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

	// Sinematik kameranın yeri: odaktan Distance uzakta, kurban->saldıran çizgisinin Sign yanında,
	// yanal yönden BehindAngle derece saldıranın arkasına dönük (omuz üstü), odaktan Height yukarıda
	static FVector ComputeShotLocation(const FVector& Focus, const FVector& VictimToAttacker, float Sign,
		float Distance, float Height, float BehindAngle);

	// Darbe boyunca yaklaşma: Alpha 0..1 ile Start'tan odağa doğru PushIn cm
	static FVector PushInLocation(const FVector& Start, const FVector& Focus, float PushIn, float Alpha);

	// Saldıranın hizalanacağı yer: kurbanın önünde Distance, sağında SideOffset (Z: VictimLocation'ınki)
	static FVector FinisherAttackerLocation(const FVector& VictimLocation, const FVector& VictimForward, const FSLFinisherEntry& Entry);

	// Elle ayarlı kamera: saldıranın dönüşüne göre yerel konum ve bakış noktasından dünya dönüşümü
	static FTransform CustomCameraTransform(const FTransform& Attacker, const FVector& LocalCamera, const FVector& LocalLookAt);

	// Tersi: dünya kamerasını saldırana göre yerel konuma ve LookDistance ilerideki bakış noktasına çevirir
	static void CameraToLocal(const FTransform& Attacker, const FTransform& Camera, float LookDistance,
		FVector& OutLocalCamera, FVector& OutLocalLookAt);

	float GetCameraFOV() const { return CameraFOV; }
	float GetCameraBehindAngle() const { return CameraBehindAngle; }
	float GetCameraPushIn() const { return CameraPushIn; }

	// Saldıranın önünde, menzilde, yerde yatan en yakın düşman
	AActor* FindGroundTarget(const AActor* Attacker) const;

	// İnfaz: önünde, menzilde (Combat Feel -> Execution), Sha Chi'si tükenmiş ayaktaki en yakın düşman
	AActor* FindExecutionTarget(const AActor* Attacker) const;

	// Öldürücü vuruş bitiriciye dönüşsün mü: şans, son düşman, bekleme süresi
	bool RollLethalFinisher(const AActor* Attacker, const AActor* Victim, bool bHeavyHit) const;

	// Kurbandan başka, menzil içinde yaşayan düşman var mı
	bool IsLastEnemy(const AActor* Attacker, const AActor* Victim) const;

	bool IsOnlyOnKillingBlow() const { return bOnlyOnKillingBlow; }

	// Kılıç dışı hasar (kaçış kesiği, kılıç dalgası) öldürmesin: en az 1 can kalır, son vuruş fatal attack olur
	static float NonLethalDamage(float Damage, float Health) { return FMath::Clamp(FMath::Min(Damage, Health - 1.f), 0.f, Damage); }
	const TArray<FSLFinisherEntry>& GetFinishers() const { return Finishers; }

protected:
	// Fatal attack yalnızca en sonda: düşmanı öldüren vuruş hep fatal attack olur; ondan önce (Sha Chi kırılması,
	// yerde yatma) hiç açılmaz. Kapalıysa eski kural: kırılmada infaz, yerdekine bitirici, öldüren vuruşta zar.
	UPROPERTY(EditDefaultsOnly, Category = "Finisher")
	bool bOnlyOnKillingBlow = true;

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
	float CameraDistance = 220.f;

	// Saldıranın kapsül merkezinden yükseklik (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera")
	float CameraHeight = -25.f;

	// Odak saldırana doğru kaysın (0 = tam ortada, 1 = saldıranın üstünde)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float CameraTowardAttacker = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera", meta = (ClampMin = "10", ClampMax = "120"))
	float CameraFOV = 50.f;

	// Yandan bakış yerine saldıranın omzunun arkasına dönüş (derece; 0 = tam yandan)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera", meta = (ClampMin = "0", ClampMax = "80"))
	float CameraBehindAngle = 35.f;

	// Bitirici boyunca kurbana doğru süzülme (cm; 0 = sabit)
	UPROPERTY(EditDefaultsOnly, Category = "Finisher|Camera", meta = (ClampMin = "0"))
	float CameraPushIn = 70.f;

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

	// bPreferBossVictim: ölmeyen boss montajı olan girişler önce (yoksa hepsinden)
	const FSLFinisherEntry* PickFinisher(ESLFinisherPose Pose, bool bPreferBossVictim = false) const;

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
	// Kameranın bitirici boyunca kurbana süzülmesi
	void UpdateCameraPush();
	FTimerHandle CameraPushTimer;
	FVector CameraPushStart = FVector::ZeroVector;
	FVector CameraPushFocus = FVector::ZeroVector;
	float CameraPushStartTime = 0.f;
	float CameraPushDuration = 1.f;
	float ActivePushIn = 0.f;   // bu bitiricide kullanılan süzülme (girişin ya da genel)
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
