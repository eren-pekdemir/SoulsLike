// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SLEffectTheme.generated.h"

class UFXSystemAsset;
class UNiagaraSystem;
class UParticleSystem;

/**
 * Bir düşmanın efekt rengi (PBZ'deki gibi: bir düşmanın tüm efektleri aynı renk).
 * Boş bırakılan alan genel ayarlardakini kullanır (Project Settings -> SoulsLike Combat Feel).
 * Ağır iz boşsa temanın hafif izi kullanılır, böylece renk korunur.
 */
UCLASS(BlueprintType)
class SOULSLIKE_API USLEffectTheme : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Effects")
	TSoftObjectPtr<UNiagaraSystem> SwingTrail;

	UPROPERTY(EditAnywhere, Category = "Effects")
	TSoftObjectPtr<UNiagaraSystem> HeavySwingTrail;

	// Eski tip (Cascade AnimTrail) kılıç izi, ör. Paragon izleri. Doluysa yukarıdaki iki izin yerine bu çizilir.
	UPROPERTY(EditAnywhere, Category = "Effects")
	TSoftObjectPtr<UParticleSystem> CascadeSwingTrail;

	// Kılıcın vurduğu noktada çıkan efekt (Niagara ya da Cascade)
	UPROPERTY(EditAnywhere, Category = "Effects")
	TSoftObjectPtr<UFXSystemAsset> HitImpactEffect;
};
