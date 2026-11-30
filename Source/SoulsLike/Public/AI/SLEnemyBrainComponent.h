// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SLEnemyBrainComponent.generated.h"

class USLEnemyPersonality;
class USLMeleeAttackAbility;

// Düşmanın bildiği bir saldırı ve ne zaman kullanılacağı
USTRUCT(BlueprintType)
struct FSLEnemyAttack
{
	GENERATED_BODY()

	// Düşmanın StartupAbilities listesinde de olmalı
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<USLMeleeAttackAbility> Ability;

	// Bu mesafeler arasındayken saldırır (cm). Uzaktaysa önce MaxRange'e yürür.
	UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0"))
	float MinRange = 0.f;

	UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0"))
	float MaxRange = 220.f;

	// Seçilme ağırlığı (büyük = sık)
	UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0"))
	float Weight = 1.f;

	// Bu saldırı bittikten sonra tekrar seçilmeden önce geçecek süre (sn)
	UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0"))
	float Cooldown = 0.f;

	// Yeteneğin kaç adımına kadar zincirlenebilir (1 = tek vuruş)
	UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "1"))
	int32 MaxComboSteps = 1;
};

/**
 * Düşmanın savaş kararları: ne zaman saldıracağı ve hangi saldırıyı seçeceği.
 * StateTree görevleri bunu sorar (SL Combat Movement: "saldırmalı mıyım", SL Melee Attack: "hangisi").
 * Seçim: menzil + bekleme süresi + ağırlık; son kullanılan saldırı tekrarlanmasın diye cezalandırılır.
 */
UCLASS(ClassGroup = (SoulsLike), meta = (BlueprintSpawnableComponent))
class SOULSLIKE_API USLEnemyBrainComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USLEnemyBrainComponent();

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

	float GetTimeUntilNextAttack() const;

	// Uzaktaki hedefe saldırı için en fazla bu kadar yürünür (cm): MaxRange + bu
	UPROPERTY(EditDefaultsOnly, Category = "Brain", meta = (ClampMin = "0"))
	float MaxApproachDistance = 350.f;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Brain")
	TObjectPtr<USLEnemyPersonality> Personality;

	UPROPERTY(EditDefaultsOnly, Category = "Brain")
	TArray<FSLEnemyAttack> Attacks;

	// Son kullanılan saldırının ağırlığı bununla çarpılır (aynı saldırı art arda gelmesin)
	UPROPERTY(EditDefaultsOnly, Category = "Brain", meta = (ClampMin = "0", ClampMax = "1"))
	float RepeatPenalty = 0.35f;

private:
	float Now() const;
	float RollAttackInterval(float Scale) const;
	bool IsReady(int32 Index, float Distance, bool bAllowApproach) const;

	float NextAttackTime = 0.f;
	int32 LastAttackIndex = INDEX_NONE;
	TArray<float> CooldownUntil;
};
