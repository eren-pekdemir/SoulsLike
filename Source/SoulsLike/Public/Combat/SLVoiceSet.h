// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/SLCombatTypes.h"
#include "SLVoiceSet.generated.h"

class USoundBase;

/**
 * Bir düşmanın kendi sesleri (efor, acı, ölüm). Bir tür boşsa genel ayarlardaki liste çalar
 * (Project Settings -> SoulsLike Combat Feel -> Enemy Voice).
 */
UCLASS(BlueprintType)
class SOULSLIKE_API USLVoiceSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Voice")
	TArray<TSoftObjectPtr<USoundBase>> Attack;

	UPROPERTY(EditAnywhere, Category = "Voice")
	TArray<TSoftObjectPtr<USoundBase>> Pain;

	UPROPERTY(EditAnywhere, Category = "Voice")
	TArray<TSoftObjectPtr<USoundBase>> Death;

	const TArray<TSoftObjectPtr<USoundBase>>& Get(ESLVoice Voice) const;
};
