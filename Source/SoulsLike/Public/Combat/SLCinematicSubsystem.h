// Boss giriş sahnesi, zafer anı ve ekrandaki ad kartı.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SLCinematicSubsystem.generated.h"

class ACameraActor;
class APawn;
class ASLEnemyCharacter;

/**
 * Giriş: kamera bossun önüne alçaktan geçer ve yavaşça yaklaşır, boss kılıcını çeker, adı ve unvanı
 * belirir; bu sürede oyuncu hareket etmez, boss saldırmaz. Boss başına bir kez.
 * Zafer: ağır çekim, müzik söner (bossun kendi işi), "yenildi" kartı.
 * HUD kartı her karede GetBanner ile okur. Ayarlar: Project Settings -> SoulsLike Presentation.
 */
UCLASS()
class SOULSLIKE_API USLCinematicSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static USLCinematicSubsystem* Get(const UObject* WorldContext);

	void ShowBanner(const FText& Title, const FText& Subtitle, float Duration);

	// Kart şu an görünüyorsa true ve yazıları ile saydamlığı
	bool GetBanner(FText& OutTitle, FText& OutSubtitle, float& OutAlpha) const;

	// Bossun giriş montajı yoksa, giriş zaten oynadıysa ya da başka giriş sürüyorsa false
	bool PlayBossIntro(ASLEnemyCharacter* Boss, APawn* Player);
	bool IsIntroPlaying() const { return bIntroPlaying; }
	bool HasPlayedIntro(const ASLEnemyCharacter* Boss) const { return IntroDone.Contains(const_cast<ASLEnemyCharacter*>(Boss)); }

	void PlayBossDefeat(ASLEnemyCharacter* Boss);

private:
	void TickIntroCamera();
	void ShowIntroBanner();
	void EndIntro();
	void ShowDefeatBanner();
	void EndDefeatSlowMotion();
	void SetPlayerFrozen(bool bFrozen);
	float RealTime() const;

	FText BannerTitle;
	FText BannerSubtitle;
	float BannerStart = -100.f;
	float BannerLength = 0.f;

	bool bIntroPlaying = false;
	float IntroStart = 0.f;
	TWeakObjectPtr<ASLEnemyCharacter> IntroBoss;
	TWeakObjectPtr<APawn> IntroPlayer;
	TWeakObjectPtr<ACameraActor> IntroCamera;
	TSet<TWeakObjectPtr<ASLEnemyCharacter>> IntroDone;
	TWeakObjectPtr<ASLEnemyCharacter> DefeatedBoss;

	FTimerHandle IntroCameraTimer;
	FTimerHandle IntroBannerTimer;
	FTimerHandle IntroEndTimer;
	FTimerHandle DefeatBannerTimer;
	FTimerHandle DefeatSlowTimer;
};
