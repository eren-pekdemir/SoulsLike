// Sunum ayarları: boss giriş sahnesi, zafer anı, ad kartı, adım sesleri, ortam müziği, boss 2. fazı.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SLPresentationSettings.generated.h"

class USoundBase;

/**
 * Project Settings -> SoulsLike Presentation. Değerler DefaultGame.ini'ye yazılır.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "SoulsLike Presentation"))
class SOULSLIKE_API USLPresentationSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USLPresentationSettings();

	// --- Boss giriş sahnesi ---
	// Kapalıyken boss oyuncuyu görünce sahnesiz doğrudan savaşa başlar (deneme sırasında hız için)
	UPROPERTY(Config, EditAnywhere, Category = "Intro")
	bool bPlayBossIntro = true;

	// Kameranın bossta kaldığı süre (sn); oyuncu bu sürede hareket etmez, boss saldırmaz
	UPROPERTY(Config, EditAnywhere, Category = "Intro", meta = (ClampMin = "0.5"))
	float IntroDuration = 4.5f;

	// Kamera bossun önünde bu uzaklıkta başlar (cm) ve IntroPushIn kadar yaklaşır
	UPROPERTY(Config, EditAnywhere, Category = "Intro", meta = (ClampMin = "50"))
	float IntroCameraDistance = 420.f;

	UPROPERTY(Config, EditAnywhere, Category = "Intro", meta = (ClampMin = "0"))
	float IntroPushIn = 170.f;

	// Kamera yüksekliği (ayaklardan, cm): alçak açı bossu heybetli gösterir
	UPROPERTY(Config, EditAnywhere, Category = "Intro")
	float IntroCameraHeight = 110.f;

	// Kameranın bakış hattından yana açısı (derece)
	UPROPERTY(Config, EditAnywhere, Category = "Intro")
	float IntroCameraSideAngle = 22.f;

	// Kameranın baktığı nokta (bossun ayaklarından yukarı, cm)
	UPROPERTY(Config, EditAnywhere, Category = "Intro")
	float IntroLookHeight = 140.f;

	UPROPERTY(Config, EditAnywhere, Category = "Intro", meta = (ClampMin = "10", ClampMax = "120"))
	float IntroFieldOfView = 55.f;

	// Oyuncu kamerasından bossa / bosstan oyuncuya geçiş (sn)
	UPROPERTY(Config, EditAnywhere, Category = "Intro", meta = (ClampMin = "0"))
	float IntroBlendIn = 0.9f;

	UPROPERTY(Config, EditAnywhere, Category = "Intro", meta = (ClampMin = "0"))
	float IntroBlendOut = 1.f;

	// Ad kartı girişin kaçıncı saniyesinde belirir
	UPROPERTY(Config, EditAnywhere, Category = "Intro", meta = (ClampMin = "0"))
	float IntroBannerDelay = 1.4f;

	// Boss kılıcını çekerken
	UPROPERTY(Config, EditAnywhere, Category = "Intro")
	TSoftObjectPtr<USoundBase> IntroDrawSound;

	// --- Ad kartı ---
	UPROPERTY(Config, EditAnywhere, Category = "Banner", meta = (ClampMin = "0.5"))
	float BannerDuration = 3.f;

	UPROPERTY(Config, EditAnywhere, Category = "Banner", meta = (ClampMin = "0.05"))
	float BannerFadeTime = 0.6f;

	// --- Zafer ---
	// Boss ölünce oyun bu hıza iner, DefeatSlowTime (gerçek sn) sürer
	UPROPERTY(Config, EditAnywhere, Category = "Defeat", meta = (ClampMin = "0.05", ClampMax = "1"))
	float DefeatDilation = 0.25f;

	UPROPERTY(Config, EditAnywhere, Category = "Defeat", meta = (ClampMin = "0"))
	float DefeatSlowTime = 2.5f;

	// "Yenildi" kartı ölümden bu kadar (gerçek sn) sonra
	UPROPERTY(Config, EditAnywhere, Category = "Defeat", meta = (ClampMin = "0"))
	float DefeatBannerDelay = 1.2f;

	UPROPERTY(Config, EditAnywhere, Category = "Defeat")
	FText DefeatSubtitle;

	// --- Boss 2. faz ---
	// 2. fazda bossun saldırıları bu kat hızlı oynar
	UPROPERTY(Config, EditAnywhere, Category = "Boss Phase", meta = (ClampMin = "1", ClampMax = "2"))
	float Phase2AttackRateScale = 1.12f;

	// --- Adım sesi ---
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps")
	TArray<TSoftObjectPtr<USoundBase>> FootstepSounds;

	UPROPERTY(Config, EditAnywhere, Category = "Footsteps", meta = (ClampMin = "0"))
	float FootstepVolume = 0.35f;

	// --- Ortam müziği (savaş dışı, seviye başında) ---
	UPROPERTY(Config, EditAnywhere, Category = "Music")
	TSoftObjectPtr<USoundBase> AmbientMusic;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
