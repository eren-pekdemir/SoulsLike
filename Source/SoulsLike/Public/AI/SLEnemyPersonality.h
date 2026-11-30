// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SLEnemyPersonality.generated.h"

/**
 * Düşmanın karakteri: aynı kod, farklı ayarlar (temkinli kılıç ustası, saldırgan haydut).
 * Oyuncuyu okuma ayarları (tepki süresi, blok/parry/kaçış olasılıkları) Parça 4'te eklenecek.
 */
UCLASS(BlueprintType)
class SOULSLIKE_API USLEnemyPersonality : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// 0 = sabırlı, uzun bekler; 1 = saldırgan, sık saldırır. Saldırı arası süreyi ölçekler.
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "1"))
	float Aggression = 0.5f;

	// İki saldırı arasında bekleme (sn, rastgele aralık), Aggression 0,5 için
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	FVector2D AttackInterval = FVector2D(1.5f, 3.5f);

	// Kombo saldırıda her sonraki adıma devam etme olasılığı
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "1"))
	float ComboChance = 0.5f;

	// Oyuncuyu ilk gördüğünde ilk saldırıdan önce bekleme oranı (AttackInterval'ın katı)
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "2"))
	float FirstAttackDelayScale = 0.5f;
};
