// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SLCombatFeelSettings.generated.h"

class USoundBase;
class UNiagaraSystem;

/**
 * Dövüş hissi: kılıç savurma sesi ve kılıç izi. Bütün karakterler (oyuncu, düşman, boss) bunu kullanır.
 * Project Settings -> Game -> SoulsLike Combat Feel. Değerler Config/DefaultGame.ini'de durur.
 * Montajlara bir şey eklemek gerekmez: WeaponTrace penceresi açılınca çalar ve iz başlar.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "SoulsLike Combat Feel"))
class SOULSLIKE_API USLCombatFeelSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Hafif saldırı savurma sesleri: her vuruşta rastgele biri (son çalan hariç)
	UPROPERTY(Config, EditAnywhere, Category = "Swing")
	TArray<TSoftObjectPtr<USoundBase>> LightSwingSounds;

	// Ağır saldırı savurma sesleri
	UPROPERTY(Config, EditAnywhere, Category = "Swing")
	TArray<TSoftObjectPtr<USoundBase>> HeavySwingSounds;

	// Her savurmada ses perdesi bu aralıkta rastgele: aynı ses art arda gelse de tekrar gibi duyulmaz
	UPROPERTY(Config, EditAnywhere, Category = "Swing")
	FVector2D SwingPitchRange = FVector2D(0.93f, 1.07f);

	UPROPERTY(Config, EditAnywhere, Category = "Swing", meta = (ClampMin = "0"))
	float SwingVolume = 1.f;

	// Kılıç izi (Niagara ribbon): kılıç ağzının süpürdüğü yüzey, WeaponTrace boyunca.
	// Ribbon Renderer "Custom Side Vector" ile açılır: genişlik yönü kılıcın kendisidir (kamera değil).
	UPROPERTY(Config, EditAnywhere, Category = "Trail")
	TSoftObjectPtr<UNiagaraSystem> SwingTrail;

	// İzin merkezinin kılıç ağzındaki yeri (0 = koruma, 1 = uç)
	UPROPERTY(Config, EditAnywhere, Category = "Trail", meta = (ClampMin = "0", ClampMax = "1"))
	float TrailBladeAlpha = 0.55f;

	// İzin genişliği (cm). 0 = kılıç ağzının uzunluğu kadar.
	UPROPERTY(Config, EditAnywhere, Category = "Trail", meta = (ClampMin = "0"))
	float TrailWidth = 0.f;

	// Genişlik bu kullanıcı parametresine verilir (Niagara'da User.RibbonWidth)
	UPROPERTY(Config, EditAnywhere, Category = "Trail")
	FName TrailWidthParameter = TEXT("RibbonWidth");

	// Kılıcın dünya yönü her karede bu kullanıcı parametresine verilir (Niagara'da User.BladeDirection, Vector)
	UPROPERTY(Config, EditAnywhere, Category = "Trail")
	FName TrailDirectionParameter = TEXT("BladeDirection");
};
