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

	// Sendeleme, yere düşme, vurulma tepkisi ya da ölüm: bu sırada hareket ve karar yok
	bool IsBusy() const;

	// IsBusy'nin baktığı durumlar
	static FGameplayTagContainer GetBusyTags();

	float GetTimeUntilNextAttack() const;

	// Saldırı durumu başladı: saldırırken oyuncuya tepki verilmez (yarıda bırakmasın)
	void NotifyAttackStarted() { bAttacking = true; }

	// --- Seriler (boss): MoveSet atanmışsa tek saldırı yerine seri seçilir ---
	bool HasMoveSet() const;

	// Bu mesafeye ve faza uygun bir seri seç (indeks). Yoksa INDEX_NONE.
	int32 ChooseString(float Distance) const;

	const FSLAttackString* GetString(int32 Index) const;

	// Seri başladı: bitene ve açılış penceresi kapanana kadar oyuncuya tepki yok
	void NotifyStringStarted(int32 StringIndex) { bAttacking = true; CurrentStringIndex = StringIndex; }

	// Seri bitti: savunmasız süre başlar (State.Opening). bWhiffed = son halka kimseye değmedi.
	void BeginOpening(int32 StringIndex, bool bWhiffed);

	bool IsInOpening() const { return OpeningEndTime > 0.f; }

	// Seri görevi çıktı (açılış bittikten ya da kesildikten sonra): bekleme süreleri başlar
	void NotifyStringFinished(int32 StringIndex);

	int32 GetPhase() const { return Phase; }

	// Oyuncuyu fark edip savaşa girdi mi (boss barı bununla belirir)
	bool HasEngaged() const { return bEngaged; }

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
	UPROPERTY(EditDefaultsOnly, Category = "Brain|Boss")
	TObjectPtr<USLMoveSet> MoveSet;

	// Boss faz 2 kişiliği (boşsa kişilik değişmez)
	UPROPERTY(EditDefaultsOnly, Category = "Brain|Boss")
	TObjectPtr<USLEnemyPersonality> Personality2;

	// Adalet: düşman saldırısının vuruştan önceki görünür hazırlığı en az bu kadar olmalı (sn).
	// Daha kısaysa oyun başında uyarı yazılır (oyuncu tepki veremez).
	UPROPERTY(EditDefaultsOnly, Category = "Brain", meta = (ClampMin = "0"))
	float MinFairWindup = 0.4f;

	// Son kullanılan saldırının ağırlığı bununla çarpılır (aynı saldırı art arda gelmesin)
	UPROPERTY(EditDefaultsOnly, Category = "Brain", meta = (ClampMin = "0", ClampMax = "1"))
	float RepeatPenalty = 0.35f;

private:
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
	bool IsAbilityActive(TSubclassOf<UGameplayAbility> AbilityClass) const;
	bool ActivateAbilityOfClass(TSubclassOf<UGameplayAbility> AbilityClass) const;
	AActor* GetTarget() const;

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
	int32 LastAttackIndex = INDEX_NONE;
	TArray<float> CooldownUntil;

	// Seriler
	int32 Phase = 1;
	bool bEngaged = false;
	int32 LastStringIndex = INDEX_NONE;
	int32 CurrentStringIndex = INDEX_NONE;
	TArray<float> StringCooldownUntil;
	float OpeningEndTime = 0.f;
};
