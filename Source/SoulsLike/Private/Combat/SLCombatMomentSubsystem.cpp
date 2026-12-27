// Fill out your copyright notice in the Description page of Project Settings.


#include "Combat/SLCombatMomentSubsystem.h"

#include "Combat/SLFeedbackFX.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/SLCameraRigComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	bool IsPlayer(const AActor* Actor)
	{
		const APawn* Pawn = Cast<APawn>(Actor);
		return Pawn && Pawn->IsPlayerControlled();
	}
}

USLCombatMomentSubsystem* USLCombatMomentSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<USLCombatMomentSubsystem>() : nullptr;
}

void USLCombatMomentSubsystem::PlayParryMoment(const AActor* Attacker, const AActor* Defender, float HitStopDuration)
{
	if (!IsPlayer(Attacker) && !IsPlayer(Defender)) return;
	// Normal parry sık olur: ekran çakması yok (gard kırılmasına saklı)

	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	KickPlayerCamera(Settings->ParryFovKick);
	PlayMoment(Settings->ParrySlowMoDilation, Settings->ParrySlowMoTime, Settings->ParryFlashAlpha, HitStopDuration);
}

void USLCombatMomentSubsystem::PlayGuardBreakMoment(const AActor* Attacker, float HitStopDuration,
	const FVector& Location)
{
	if (!IsPlayer(Attacker)) return;
	PlayImpactFrame(Location);

	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	KickPlayerCamera(Settings->GuardBreakFovKick);
	PlayMoment(Settings->GuardBreakSlowMoDilation, Settings->GuardBreakSlowMoTime, Settings->GuardBreakFlashAlpha,
		HitStopDuration);
}

void USLCombatMomentSubsystem::PlayImpactFrame(const FVector& Location)
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const float Now = GetWorld()->GetRealTimeSeconds();
	if (Settings->ImpactFrameEffect.IsNull() || Now - LastImpactFrameTime < Settings->ImpactFrameCooldown) return;

	if (UNiagaraSystem* Effect = SLFeedbackFX::LoadKept(Settings->ImpactFrameEffect))
	{
		LastImpactFrameTime = Now;
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Effect, Location);
	}
}

void USLCombatMomentSubsystem::PlayPerfectDodgeMoment(const AActor* Source)
{
	if (!IsPlayer(Source)) return;
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	KickPlayerCamera(Settings->ParryFovKick);
	PlayZoomBlur(Source);
	PlayMoment(Settings->PerfectDodgeSlowMoDilation, Settings->PerfectDodgeSlowMoTime, Settings->ParryFlashAlpha, 0.01f);
}

void USLCombatMomentSubsystem::PlayAttackFlashMoment()
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	PlayMoment(Settings->AttackFlashSlowMoDilation, Settings->AttackFlashSlowMoTime, /*FlashAlpha*/ 0.f, 0.01f);
}

void USLCombatMomentSubsystem::PlaySkillMoment(const AActor* Source)
{
	if (!IsPlayer(Source)) return;
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	LastImpactFrameTime = -100.f;   // özel hamle her zaman çakar
	PlayImpactFrame(Source->GetActorLocation() + FVector(0.f, 0.f, 60.f));
	Flash(Settings->ParryFlashAlpha);
	KickPlayerCamera(Settings->GuardBreakFovKick);
	PlayZoomBlur(Source);
}

void USLCombatMomentSubsystem::PlayZoomBlur(const AActor* Source)
{
	if (!IsPlayer(Source)) return;
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	if (Settings->ZoomBlurEffect.IsNull()) return;

	if (UNiagaraSystem* Effect = SLFeedbackFX::LoadKept(Settings->ZoomBlurEffect))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Effect, Source->GetActorLocation());
	}
}

void USLCombatMomentSubsystem::PlayHeavyHitMoment(const AActor* Attacker)
{
	if (IsPlayer(Attacker)) KickPlayerCamera(GetDefault<USLCombatFeelSettings>()->HeavyHitFovKick);
}

void USLCombatMomentSubsystem::KickPlayerCamera(float ExtraFieldOfView) const
{
	if (ExtraFieldOfView <= 0.f) return;
	if (USLCameraRigComponent* Rig = USLCameraRigComponent::FindOn(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Rig->Kick(ExtraFieldOfView);
	}
}

void USLCombatMomentSubsystem::PlayMoment(float Dilation, float RealTime, float FlashAlpha, float HitStopDuration)
{
	// Başka bir yavaşlama (bitirici) sürüyorsa ona dokunma
	if (!bOwnsDilation && !FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), 1.f)) return;

	Flash(FlashAlpha);
	if (Dilation >= 1.f || RealTime <= 0.f) return;

	PendingDilation = FMath::Clamp(Dilation, 0.05f, 1.f);
	PendingTime = RealTime;
	GetWorld()->GetTimerManager().SetTimer(StartTimer,
		FTimerDelegate::CreateUObject(this, &USLCombatMomentSubsystem::StartSlowMotion),
		FMath::Max(HitStopDuration, 0.01f), false);
}

void USLCombatMomentSubsystem::YieldSlowMotion()
{
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(StartTimer);
	Timers.ClearTimer(StopTimer);
	StopSlowMotion();
}

void USLCombatMomentSubsystem::StartSlowMotion()
{
	// Beklerken başka bir sahne zamanı yavaşlattıysa karışma
	if (!bOwnsDilation && !FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), 1.f)) return;
	UGameplayStatics::SetGlobalTimeDilation(this, PendingDilation);
	bOwnsDilation = true;

	// Zamanlayıcı oyun zamanıyla sayar: gerçek süre için yavaşlamayla çarp
	GetWorld()->GetTimerManager().SetTimer(StopTimer,
		FTimerDelegate::CreateUObject(this, &USLCombatMomentSubsystem::StopSlowMotion),
		FMath::Max(PendingTime * PendingDilation, 0.01f), false);
}

void USLCombatMomentSubsystem::StopSlowMotion()
{
	if (!bOwnsDilation) return;
	bOwnsDilation = false;
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
}

void USLCombatMomentSubsystem::Flash(float Alpha) const
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	if (Alpha <= 0.f) return;

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (PC && PC->PlayerCameraManager)
	{
		// Sıcak beyaz, kısa: kıvılcımın göze çarpması gibi
		PC->PlayerCameraManager->StartCameraFade(Alpha, 0.f, Settings->ParryFlashTime,
			Settings->ParryFlashColor, /*bShouldFadeAudio*/ false, /*bHoldWhenFinished*/ false);
	}
}
