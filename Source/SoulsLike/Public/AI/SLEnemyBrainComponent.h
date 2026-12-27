// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "SLEnemyBrainComponent.generated.h"

class AController;
class UAbilitySystemComponent;
class UGameplayAbility;
class USLEnemyPersonality;
class USLMeleeAttackAbility;
class USLMoveSet;
struct FSLAttackString;

// Oyuncunun saldırısına verilen tepki
UENUM()
enum class ESLReaction : uint8
{
	None,
	Noticing,   // hazırlığı gördü, tepki süresi doluyor
	Blocking,
	Dodging
};

// Düşmanın bildiği bir saldırı ve ne zaman kullanılacağı
USTRUCT(BlueprintType)
struct FSLEnemyAttack
{
	GENERATED_BODY()

	// Düşmanın StartupAbilities listesinde de olmalı
	UPROPERTY(EditAnywhere)
	TSubclassOf<USLMeleeAttackAbility> Ability;

	// Bu mesafeler arasındayken saldırır (cm). Uzaktaysa önce MaxRange'e yürür.
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float MinRange = 0.f;

	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float MaxRange = 220.f;

	// Seçilme ağırlığı (büyük = sık)
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float Weight = 1.f;

	// Bu saldırı bittikten sonra tekrar seçilmeden önce geçecek süre (sn)
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float Cooldown = 0.f;

	// Yeteneğin kaç adımına kadar zincirlenebilir (1 = tek vuruş)
	UPROPERTY(EditAnywhere, meta = (ClampMin = "1"))
	int32 MaxComboSteps = 1;
};

/**
 * Düşmanın savaş kararları: ne zaman saldıracağı ve hangi saldırıyı seçeceği.
 * StateTree görevleri bunu sorar (SL Combat Movement: "saldırmalı mıyım", SL Melee Attack: "hangisi").
 * Seçim: menzil + bekleme süresi + ağırlık; son kullanılan saldırı tekrarlanmasın diye cezalandırılır.
 *
 * Oyuncuyu okuma: oyuncudaki State.Attack.*.Windup tag'ini her karede izler. Görünce tepki süresi
 * kadar bekler, sonra kişiliğine göre bloklar ya da kaçar. Oyuncunun saldırısı bitince
 * PunishChance ile hemen karşı saldırıya geçer.
 */
UCLASS(ClassGroup = (SoulsLike), meta = (BlueprintSpawnableComponent))
class SOULSLIKE_API USLEnemyBrainComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USLEnemyBrainComponent();

	// Controller'ın yönettiği düşmanın beyni (yoksa nullptr). StateTree görevleri bunu kullanır.
	static USLEnemyBrainComponent* FindFor(const AController* Controller);

	// Saldırı zamanı geldi mi: bekleme bitti, jeton alınabilir, uygun saldırı var
	bool WantsToAttack(const AActor* Target) const;

	// Bu mesafeye uygun bir saldırı seç (indeks). Yoksa INDEX_NONE.
	int32 ChooseAttack(float Distance) const;

	const FSLEnemyAttack* GetAttack(int32 Index) const;

	// Kombo uzunluğu: her adımda ComboChance ile devam (1..MaxComboSteps)
	int32 RollComboSteps(int32 Index) const;

	// Saldırı bitti (vurdu, ıskaladı ya da kesildi): bekleme süreleri başlar
	void NotifyAttackFinished(int32 Index);

	// Savaş başladı / yeniden konumlanmaya dönüldü: bekleme geçmişteyse kısa bir ilk bekleme ver
	void NotifyEngaged();

	// Giriş sahnesi oynayamadıysa bir daha bekleme
	void MarkIntroSkipped() { bIntroSkipped = true; NotifyEngaged(); }

	// Boss müziği: oyuncuyla dövüşüyorsa bu fazın parçası
	void UpdateMusic() const;

	// Sendeleme, yere düşme, vurulma tepkisi ya da ölüm: bu sırada hareket ve karar yok
	bool IsBusy() const;

	// IsBusy'nin baktığı durumlar
	static const FGameplayTagContainer& GetBusyTags();

	// Saldırı durumu başladı: saldırırken oyuncuya tepki verilmez (yarıda bırakmasın)
	void NotifyAttackStarted() { bAttacking = true; bRecoveryRetreatRequested = false; }

	// --- Seriler (boss): MoveSet atanmışsa tek saldırı yerine seri seçilir ---
	bool HasMoveSet() const;
	const USLMoveSet* GetMoveSet() const { return MoveSet; }

	// Bu mesafeye ve faza uygun bir seri seç (indeks). Yoksa INDEX_NONE.
	int32 ChooseString(float Distance) const;

	const FSLAttackString* GetString(int32 Index) const;

	// Seri başladı: bitene ve açılış penceresi kapanana kadar oyuncuya tepki yok
	void NotifyStringStarted(int32 StringIndex) { bAttacking = true; CurrentStringIndex = StringIndex; bCloseInNext = false; bRecoveryRetreatRequested = false; }

	// Seri bitti: savunmasız süre başlar (State.Opening). bWhiffed = son halka kimseye değmedi.
	void BeginOpening(int32 StringIndex, bool bWhiffed);

	bool IsInOpening() const { return OpeningEndTime > 0.f; }

	// Seri sonu: havalanarak geri sekme yeteneğini başlatır (StartupAbilities'te yoksa false).
	// Sekerse sonraki seri uzaktan atılan bir skill olur (NotifyRetreated).
	bool TryRetreat();

	// Geri sekti: sonraki seçim atılma serilerinden (yeni seri başlayınca biter)
	void NotifyRetreated() { bCloseInNext = true; }

	// Seri görevi çıktı (açılış bittikten ya da kesildikten sonra): bekleme süreleri başlar
	void NotifyStringFinished(int32 StringIndex);

	int32 GetPhase() const { return Phase; }

	// Sha Chi doldu: hemen saldırmaz, geri atılır ve RecoveryAttackDelay bekler (oyuncu görsün)
	void NotifyRecoveredFromExhaustion();
	float GetSecondsUntilNextAttack() const;
	bool WasRecoveryRetreatRequested() const { return bRecoveryRetreatRequested; }
	// Toparlanma beklemesi sürüyor: saldırmadan önce uzakta durur (oyuncu saldırıyı görsün)
	bool IsKeepingDistance() const;
	float GetRecoveryKeepDistance() const { return RecoveryKeepDistance; }

	// Deneme döngüsü: bu seriyi (ad, ad parçası ya da sıra no) tekrar tekrar yap. Boş = kapalı.
	// Sahnedeki boss'u seç -> Details -> Debug. Konsoldaki SL.Boss.TestString doluysa o geçerli.
	UPROPERTY(EditAnywhere, Category = "Debug")
	FString TestString;

	void SetTestString(const FString& Value) { TestString = Value; }

	// Skill galerisi: oyuncu görülmüyorken saldırılacak kukla (sahnede, bölmedeki boss'un Details'inden)
	UPROPERTY(EditInstanceOnly, Category = "Debug")
	TObjectPtr<AActor> PracticeTarget;

	AActor* GetPracticeTarget() const { return PracticeTarget; }

	// Saldırı jetonu beklenir mi: deneme döngüsündeki boss beklemez (galeride bölmeler birbirini beklemesin)
	bool UsesAttackTokens() const;

	// --- Deneme döngüsü (konsol: SL.Boss.TestString <ad|parça|sıra>, boş = kapalı) ---
	// Açıkken boss yalnızca o seriyi yapar: bekleme yok, yürümez, her seride başlangıç noktasına döner.
	int32 GetTestStringIndex() const;
	bool IsTestLoopActive() const { return GetTestStringIndex() != INDEX_NONE; }

	// Boss'u ilk konumuna (BeginPlay) koyar ve hedefe döndürür
	void ResetToTestAnchor(const AActor* Target) const;

	// Oyuncuyu fark edip savaşa girdi mi (boss barı bununla belirir)
	// (galeride kuklaya vuran boss sayılmaz: oyuncu hedefte olmalı)
	bool HasEngaged() const;

	// Faz 2: Personality2 atanmışsa kişilik değişir
	void SetPhase(int32 NewPhase);

	ESLReaction GetReaction() const { return Reaction; }

	// Blokluyor ya da kaçıyor: bu sırada yürümez (montaj tam gövde, ayak kayar)
	bool IsReacting() const { return Reaction == ESLReaction::Blocking || Reaction == ESLReaction::Dodging; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	// Uzaktaki hedefe saldırı için en fazla bu kadar yürünür (cm): MaxRange + bu
	UPROPERTY(EditDefaultsOnly, Category = "Brain", meta = (ClampMin = "0"))
	float MaxApproachDistance = 350.f;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Brain")
	TObjectPtr<USLEnemyPersonality> Personality;

	// Oyuncu bu mesafeden uzaktaysa ya da bize dönük değilse saldırısına tepki verilmez (cm, derece)
	UPROPERTY(EditDefaultsOnly, Category = "Brain|Reading", meta = (ClampMin = "0"))
	float ReactRange = 450.f;

	UPROPERTY(EditDefaultsOnly, Category = "Brain|Reading", meta = (ClampMin = "0", ClampMax = "180"))
	float ReactMaxAngle = 60.f;

	// Kaçış için yanda/arkada bu kadar boş NavMesh gerekir (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Brain|Reading", meta = (ClampMin = "0"))
	float DodgeClearance = 250.f;

	// Blok, oyuncunun saldırısı bitse de en az bu kadar, en fazla şu kadar tutulur (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Brain|Reading", meta = (ClampMin = "0"))
	float MinBlockTime = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Brain|Reading", meta = (ClampMin = "0"))
	float MaxBlockTime = 2.5f;

	// Parry penceresi oyuncunun hazırlığı bittikten (kılıç inmeye başladıktan) sonra bu kadar açık kalır (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Brain|Reading", meta = (ClampMin = "0"))
	float ParryActiveTime = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Brain")
	TArray<FSLEnemyAttack> Attacks;

	// Boss: saldırı serileri. Atanmışsa Attacks yerine bu kullanılır.
	// Sahnedeki tek bir boss'ta da değiştirilebilir (skill galerisi bölmeleri kendi setini kullanır).
	UPROPERTY(EditAnywhere, Category = "Brain|Boss")
	TObjectPtr<USLMoveSet> MoveSet;

	// Boss faz 2 kişiliği (boşsa kişilik değişmez)
	UPROPERTY(EditDefaultsOnly, Category = "Brain|Boss")
	TObjectPtr<USLEnemyPersonality> Personality2;

	// Sersemlikten toparlanınca ilk saldırıdan önceki bekleme (sn)
	UPROPERTY(EditAnywhere, Category = "Brain", meta = (ClampMin = "0"))
	float RecoveryAttackDelay = 2.f;

	// Toparlanma beklemesinde tutulan mesafe (cm): oyuncunun atılma kesiği menzilinin (750) dışı
	UPROPERTY(EditAnywhere, Category = "Brain", meta = (ClampMin = "0"))
	float RecoveryKeepDistance = 850.f;

	// Adalet: düşman saldırısının vuruştan önceki görünür hazırlığı en az bu kadar olmalı (sn).
	// Daha kısaysa oyun başında uyarı yazılır (oyuncu tepki veremez).
	UPROPERTY(EditDefaultsOnly, Category = "Brain", meta = (ClampMin = "0"))
	float MinFairWindup = 0.4f;

	// Son kullanılan saldırının ağırlığı bununla çarpılır (aynı saldırı art arda gelmesin)
	UPROPERTY(EditDefaultsOnly, Category = "Brain", meta = (ClampMin = "0", ClampMax = "1"))
	float RepeatPenalty = 0.35f;

private:
	FVector TestAnchor = FVector::ZeroVector;

	float Now() const;
	float RollAttackInterval(float Scale) const;

	// Oyuncu baskı mesafesinde mi (Personality -> Pressure)
	bool IsUnderPressure() const;
	bool IsReady(int32 Index, float Distance, bool bAllowApproach) const;
	void WarnUnfairWindup(const USLMeleeAttackAbility* Ability) const;
	void TickOpening();
	void DrawBossDebug() const;

	// --- Okuma ---
	void UpdateReading(const AActor* Target, const UAbilitySystemComponent* TargetASC);
	void React(const AActor* Target, bool bHeavy);
	bool TryBlock();
	bool TryParry();
	void SetParrying(bool bParrying);
	bool TryDodge(const AActor* Target);
	void StopBlocking();
	void EndReaction();
	bool IsFacingUs(const AActor* Target) const;
	/** Atanan kişilik; atanmadıysa varsayılan ayarlar */
	const USLEnemyPersonality& GetPersonality() const;
	bool IsAbilityActive(TSubclassOf<UGameplayAbility> AbilityClass) const;
	bool ActivateAbilityOfClass(TSubclassOf<UGameplayAbility> AbilityClass) const;
	AActor* GetTarget() const;

	// Oyuncuyla ilk karşılaşmada bossun giriş sahnesini başlatır (ya da sürüyorsa bekler)
	bool DeferForBossIntro();
	bool bIntroSkipped = false;

	ESLReaction Reaction = ESLReaction::None;
	float ReactAt = 0.f;
	float ReactionStart = 0.f;
	bool bNoticedHeavy = false;
	bool bPrevTargetWindup = false;
	bool bPrevTargetAttacking = false;
	bool bReactedToThisAttack = false;
	bool bAttacking = false;

	// Parry penceresi: hazırlık boyunca açık, hazırlık bittikten sonra ParryActiveTime daha
	bool bParryWindow = false;
	float ParryCloseTime = 0.f;

	float NextAttackTime = 0.f;
	bool bRecoveryRetreatRequested = false;
	int32 LastAttackIndex = INDEX_NONE;
	TArray<float> CooldownUntil;

	// Seriler
	int32 Phase = 1;
	bool bEngaged = false;
	int32 LastStringIndex = INDEX_NONE;

	// Geri sekti: sonraki seri uzaktan atılarak gelir
	bool bCloseInNext = false;
	int32 CurrentStringIndex = INDEX_NONE;
	TArray<float> StringCooldownUntil;
	float OpeningEndTime = 0.f;
};
