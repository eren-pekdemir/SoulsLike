// Fill out your copyright notice in the Description page of Project Settings.

#include "Combat/SLFlyingSwordRules.h"

namespace SLFlyingSwordRules
{
	FVector ArcSlotOffset(int32 Index, int32 Count, float Radius, float Height, float Forward)
	{
		constexpr float HalfSpreadDeg = 60.f;
		const int32 Clamped = FMath::Clamp(Index, 0, FMath::Max(Count - 1, 0));
		const float Alpha = Count > 1 ? static_cast<float>(Clamped) / (Count - 1) : 0.5f;
		const float Angle = FMath::DegreesToRadians(FMath::Lerp(-HalfSpreadDeg, HalfSpreadDeg, Alpha));
		return FVector(Forward, Radius * FMath::Sin(Angle), Height + Radius * FMath::Cos(Angle));
	}

	FVector MeteorControlPoint(const FVector& Start, const FVector& Target, float Height, float ApexAt)
	{
		// Yükseklik yoksa kontrol noktası tam ortada: Bezier düz çizgiye iner
		const float At = Height > 0.f ? FMath::Clamp(ApexAt, 0.f, 1.f) : 0.5f;
		return FMath::Lerp(Start, Target, At) + FVector(0.f, 0.f, FMath::Max(Height, 0.f));
	}

	FVector BezierPoint(const FVector& A, const FVector& Control, const FVector& B, float Alpha)
	{
		const float U = 1.f - Alpha;
		return U * U * A + 2.f * U * Alpha * Control + Alpha * Alpha * B;
	}

	FVector BezierTangent(const FVector& A, const FVector& Control, const FVector& B, float Alpha)
	{
		return 2.f * (1.f - Alpha) * (Control - A) + 2.f * Alpha * (B - Control);
	}

	float LaunchDelay(int32 Index, float SummonTime, float Interval)
	{
		return SummonTime + Index * Interval;
	}

	float FinishDelay(int32 Count, float SummonTime, float Interval, float RiseLead)
	{
		const float LastLaunch = LaunchDelay(FMath::Max(Count - 1, 0), SummonTime, Interval);
		return FMath::Max(LastLaunch - FMath::Max(RiseLead, 0.f), LaunchDelay(0, SummonTime, Interval));
	}

	bool ShouldShatter(ESLHitResult Result)
	{
		return Result == ESLHitResult::Blocked || Result == ESLHitResult::GuardBroken
			|| Result == ESLHitResult::Parried;
	}

	bool ShouldPassThrough(const AActor* Other, const AActor* Instigator, bool bOtherIsSword,
		bool bOtherDodgingInvulnerable)
	{
		return !Other || Other == Instigator || bOtherIsSword || bOtherDodgingInvulnerable;
	}
}
