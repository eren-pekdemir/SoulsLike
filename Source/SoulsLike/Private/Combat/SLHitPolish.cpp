// Fill out your copyright notice in the Description page of Project Settings.

#include "Combat/SLHitPolish.h"
#include "Combat/SLCombatFeelSettings.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

bool SLHitPolish::IsFleshHit(ESLHitResult Result)
{
	return Result == ESLHitResult::Hit || Result == ESLHitResult::Knockdown;
}

bool SLHitPolish::PlaysImpactSparks(ESLHitResult Result, bool bVictimIsPlayer)
{
	return bVictimIsPlayer || !IsFleshHit(Result);
}

FLinearColor SLHitPolish::HitFlashColor(ESLAttackType Type, bool bVictimIsPlayer, const USLCombatFeelSettings* Settings)
{
	if (!Settings) return FLinearColor::Black;
	const FLinearColor& Base = bVictimIsPlayer ? Settings->HitFlashPlayerColor
		: (Type == ESLAttackType::Heavy ? Settings->HitFlashHeavyColor : Settings->HitFlashLightColor);
	return Base * Settings->HitFlashGlow;
}

float SLHitPolish::HitFlashAlpha(float Elapsed, float Duration)
{
	if (Duration <= 0.f || Elapsed < 0.f || Elapsed >= Duration) return 0.f;
	return 1.f - Elapsed / Duration;
}

bool SLHitPolish::IsComboCloser(bool bAttackerIsPlayer, ESLAttackType Type, bool bLastStep, int32 StepCount)
{
	return bAttackerIsPlayer && Type == ESLAttackType::Light && bLastStep && StepCount > 1;
}

float SLHitPolish::StunnedDamage(float Base, bool bAttackerIsPlayer, bool bVictimExhausted, float Multiplier)
{
	return bAttackerIsPlayer && bVictimExhausted ? Base * FMath::Max(Multiplier, 1.f) : Base;
}

FSLRumbleSpec SLHitPolish::RumbleFor(ESLRumble Kind, const USLCombatFeelSettings* Settings)
{
	if (!Settings || !Settings->bRumble) return FSLRumbleSpec();
	switch (Kind)
	{
	case ESLRumble::LightHit: return Settings->RumbleLightHit;
	case ESLRumble::HeavyHit: return Settings->RumbleHeavyHit;
	case ESLRumble::TookHit:  return Settings->RumbleTookHit;
	case ESLRumble::Parry:    return Settings->RumbleParry;
	}
	return FSLRumbleSpec();
}

void SLHitPolish::PlayRumble(const AActor* Character, ESLRumble Kind)
{
	const APawn* Pawn = Cast<APawn>(Character);
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC) return;

	const FSLRumbleSpec Spec = RumbleFor(Kind, GetDefault<USLCombatFeelSettings>());
	if (Spec.Intensity <= 0.f || Spec.Duration <= 0.f) return;
	// Büyük motor gövdeyi, küçük motor keskinliği verir: ikisi birden
	PC->PlayDynamicForceFeedback(Spec.Intensity, Spec.Duration, true, true, true, true);
}

bool SLHitPolish::IsExecutionTarget(bool bExhausted, bool bDown, bool bDead, float Distance, float FacingDot,
	float Range, float MinFacingDot)
{
	return bExhausted && !bDown && !bDead && Distance <= Range && FacingDot >= MinFacingDot;
}

int32 SLHitPolish::PhaseTrackIndex(int32 Phase, int32 NumTracks)
{
	if (NumTracks <= 0) return INDEX_NONE;
	return FMath::Clamp(Phase - 1, 0, NumTracks - 1);
}

bool SLHitPolish::ShouldSwitchTrack(const UObject* Current, const UObject* Next)
{
	return Next && Next != Current;
}
