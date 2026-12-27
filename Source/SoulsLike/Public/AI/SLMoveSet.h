// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/SLCombatTypes.h"
#include "SLMoveSet.generated.h"

class USLMeleeAttackAbility;

// Serinin bir halkası: bir saldırı yeteneğinin ilk ComboSteps adımı
USTRUCT(BlueprintType)
struct FSLStringLink
{
	GENERATED_BODY()

	// Düşmanın StartupAbilities listesinde de olmalı
	UPROPERTY(EditAnywhere)
	TSubclassOf<USLMeleeAttackAbility> Ability;

	UPROPERTY(EditAnywhere, meta = (ClampMin = "1"))
	int32 ComboSteps = 1;

	// Önceki halka bittikten sonra bekleme (sn). 0 = önceki yeteneğin iptal penceresinde hemen geç.
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float Gap = 0.f;

	// Bu dizide yeteneğin son vuruş rengini ez (ör. Skill 3: kılıçlarla mavi, tek başına kırmızı)
	UPROPERTY(EditAnywhere)
	bool bOverrideColor = false;

	UPROPERTY(EditAnywhere, meta = (EditCondition = "bOverrideColor"))
	ESLAttackColor Color = ESLAttackColor::None;
};

UENUM(meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class ESLBossPhaseFlag : uint8
{
	None = 0 UMETA(Hidden),
	Phase1 = 1 << 0,
	Phase2 = 1 << 1
};
ENUM_CLASS_FLAGS(ESLBossPhaseFlag);

/**
 * Öğrenilebilir saldırı serisi: halkalar sırayla oynar, sonunda boss savunmasız kalır (açılış penceresi).
 */
USTRUCT(BlueprintType)
struct FSLAttackString
{
	GENERATED_BODY()

	// Hata ayıklama yazısında görünür
	UPROPERTY(EditAnywhere)
	FName Name;

	UPROPERTY(EditAnywhere)
	TArray<FSLStringLink> Links;

	// İlk halkanın menzili (cm). Uzaktaysa önce MaxRange'e yürür.
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float MinRange = 0.f;

	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float MaxRange = 220.f;

	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float Weight = 1.f;

	// Seri bittikten sonra tekrar seçilmeden önce (sn)
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float Cooldown = 0.f;

	// Hangi fazlarda seçilebilir (bit 0 = faz 1, bit 1 = faz 2)
	UPROPERTY(EditAnywhere, meta = (Bitmask, BitmaskEnum = "/Script/SoulsLike.ESLBossPhaseFlag"))
	uint8 PhaseMask = 0b01;

	// Seri bitince savunmasız süre (sn)
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float OpeningTime = 0.8f;

	// Seri bitince havalanarak geri sekme olasılığı (0-1). Sekerse açılış penceresi olmaz.
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0", ClampMax = "1"))
	float RetreatChance = 0.f;

	// Uzaktan atılarak gelen seri (Iai, tek AirSlam): geri sekmeden sonra bekleme süresine bakılmadan seçilir
	UPROPERTY(EditAnywhere)
	bool bGapCloser = false;

	// Son halka kimseye değmediyse açılışa eklenir (sn)
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float WhiffOpeningBonus = 0.f;
};

/**
 * Bir düşmanın (boss) seri listesi. Beyin buradan seçer; boşsa eski Attacks listesi kullanılır.
 */
UCLASS(BlueprintType)
class SOULSLIKE_API USLMoveSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Strings")
	TArray<FSLAttackString> Strings;

	// Faz 2'de açılış süreleri bununla çarpılır (ıska payı hariç)
	UPROPERTY(EditAnywhere, Category = "Strings", meta = (ClampMin = "0.1", ClampMax = "1"))
	float Phase2OpeningScale = 0.75f;
};
