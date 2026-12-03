// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SLEnemyPersonality.generated.h"

/**
 * Düşmanın karakteri: aynı kod, farklı ayarlar (temkinli kılıç ustası, saldırgan haydut).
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

	// --- Baskı: oyuncu yakındayken düşman nefes aldırmaz (parry ve gard kırma fırsatı doğar) ---
	// Oyuncu bu mesafedeyse (cm) baskı kuralları geçerli
	UPROPERTY(EditDefaultsOnly, Category = "Pressure", meta = (ClampMin = "0"))
	float PressureRange = 400.f;

	// Baskıda saldırı arası bekleme bu katla kısalır (1 = kısalmaz)
	UPROPERTY(EditDefaultsOnly, Category = "Pressure", meta = (ClampMin = "0.1", ClampMax = "1"))
	float PressureIntervalScale = 0.4f;

	// Baskıda kombo devam olasılığına eklenir (daha uzun seriler)
	UPROPERTY(EditDefaultsOnly, Category = "Pressure", meta = (ClampMin = "0", ClampMax = "1"))
	float PressureComboBonus = 0.25f;

	// Saldırı bitince beklemeden hemen yeni saldırıya geçme olasılığı (zincirleme baskı)
	UPROPERTY(EditDefaultsOnly, Category = "Pressure", meta = (ClampMin = "0", ClampMax = "1"))
	float ChainAttackChance = 0.35f;

	// Zincirleme saldırıdan önceki kısa nefes (sn, rastgele aralık): okunabilir kalsın
	UPROPERTY(EditDefaultsOnly, Category = "Pressure")
	FVector2D ChainAttackDelay = FVector2D(0.2f, 0.4f);

	// --- Oyuncuyu okuma ---
	// Oyuncunun saldırı hazırlığını fark etme süresi (sn, rastgele aralık). İnsan gibi: 0,2-0,4.
	// Hazırlığı bundan kısa saldırılara tepki veremez.
	UPROPERTY(EditDefaultsOnly, Category = "Reading")
	FVector2D ReactionTime = FVector2D(0.2f, 0.4f);

	// Hafif saldırıya blokla karşılık verme olasılığı
	UPROPERTY(EditDefaultsOnly, Category = "Reading", meta = (ClampMin = "0", ClampMax = "1"))
	float BlockChance = 0.5f;

	// Hafif saldırıya zamanlı parry ile karşılık verme olasılığı (önce bu denenir, sonra blok).
	// Parry, vuruş anını kapsayan kısa bir pencerede kesin tutar; savuşturulan oyuncu sendeler.
	UPROPERTY(EditDefaultsOnly, Category = "Reading", meta = (ClampMin = "0", ClampMax = "1"))
	float ParryChance = 0.15f;

	// Ağır saldırıdan kaçma olasılığı
	UPROPERTY(EditDefaultsOnly, Category = "Reading", meta = (ClampMin = "0", ClampMax = "1"))
	float DodgeChance = 0.4f;

	// Hafif saldırıdan kaçma olasılığı: parry ve bloktan önce denenir (nadir, sürpriz bir hareket)
	UPROPERTY(EditDefaultsOnly, Category = "Reading", meta = (ClampMin = "0", ClampMax = "1"))
	float LightDodgeChance = 0.1f;

	// Blok ya da kaçıştan sonra oyuncunun saldırısı bitince hemen karşı saldırı olasılığı
	UPROPERTY(EditDefaultsOnly, Category = "Reading", meta = (ClampMin = "0", ClampMax = "1"))
	float PunishChance = 0.6f;
};
