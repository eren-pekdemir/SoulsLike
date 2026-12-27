// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SLCombatMomentSubsystem.generated.h"

/**
 * Dövüşün önemli anlarına ağırlık: kısa slow-mo ve ekran parlaması.
 * Parry (oyuncu savuşturduğunda da, savuşturulduğunda da) ve oyuncunun gard kırması. Ayarlar SoulsLike Combat Feel'de.
 * Oyuncunun dahil olmadığı anlar (iki düşman) sahnelenmez; bitiricinin slow-mo'su sürerken de karışmaz.
 */
UCLASS()
class SOULSLIKE_API USLCombatMomentSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static USLCombatMomentSubsystem* Get(const UObject* WorldContext);

	// HitStopDuration: parry'nin kendi donması; slow-mo bu bittikten sonra başlar (aynı anda olursa donma uzar)
	void PlayParryMoment(const AActor* Attacker, const AActor* Defender, float HitStopDuration);

	// Yalnızca oyuncu saldırırken (düşmanın gardını kırdı)
	void PlayGuardBreakMoment(const AActor* Attacker, float HitStopDuration, const FVector& Location);

	// Vuruş çakması (Impact Frame) bu noktada; bekleme süresindeyse atlanır
	void PlayImpactFrame(const FVector& Location);

	// Kusursuz kaçış: kısa yavaşlama, hız bulanıklığı, hafif parlama
	void PlayPerfectDodgeMoment(const AActor* Source);

	// Özel hamle başlangıcı: ekran çakması, parlama, kamera itmesi
	void PlaySkillMoment(const AActor* Source);

	// Hız bulanıklığı (Zoom Blur): oyuncunun atılma anı
	void PlayZoomBlur(const AActor* Source);

	// Boss'un renkli vuruşu gelmek üzere (Skill 6): kısa ağır çekim
	void PlayAttackFlashMoment();

	// Daha büyük bir sahne (zafer, bitirici) zamanı devralıyor: süren ve bekleyen yavaşlama bırakılır
	void YieldSlowMotion();

	// Oyuncunun isabet eden ağır vuruşu: yalnızca kamera itmesi
	void PlayHeavyHitMoment(const AActor* Attacker);

private:
	// Ortak akış: parlama hemen, yavaşlama donma bittikten sonra
	void PlayMoment(float Dilation, float RealTime, float FlashAlpha, float HitStopDuration);
	void StartSlowMotion();
	void StopSlowMotion();
	void Flash(float Alpha) const;
	void KickPlayerCamera(float ExtraFieldOfView) const;

	float PendingDilation = 1.f;
	float PendingTime = 0.f;

	float LastImpactFrameTime = -100.f;

	FTimerHandle StartTimer;
	FTimerHandle StopTimer;
	bool bOwnsDilation = false;
};
