// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SLGameMode.generated.h"

/**
 * Oyun kuralları: oyuncu ölünce kısa bir bekleme, ekran kararır, karşılaşma baştan başlar
 * (aynı seviye yeniden yüklenir).
 */
UCLASS()
class SOULSLIKE_API ASLGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	void NotifyPlayerDied();

protected:
	// Bölüm açılınca ortam müziği (Project Settings -> SoulsLike Presentation -> AmbientMusic)
	virtual void BeginPlay() override;

	// Ölüm anından kararmaya kadar (sn): ölüm animasyonu görünsün
	UPROPERTY(EditDefaultsOnly, Category = "Restart", meta = (ClampMin = "0"))
	float RestartDelay = 1.5f;

	// Kararma süresi (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Restart", meta = (ClampMin = "0"))
	float FadeTime = 1.f;

private:
	void BeginFade();
	void ReloadLevel();

	FTimerHandle RestartTimer;
	bool bRestarting = false;
};
