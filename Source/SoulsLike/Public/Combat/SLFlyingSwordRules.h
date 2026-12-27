// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Combat/SLCombatTypes.h"

// Uçan kılıç yeteneğinin saf kuralları (dünya yok; testler doğrudan dener)
namespace SLFlyingSwordRules
{
	/**
	 * Kılıç yuvası (aktörün yerel uzayında): baş üstünde -60°..+60° yay, Y-Z düzleminde.
	 * Ofset = (Forward, Radius*sin a, Height + Radius*cos a). Tek kılıç tam tepede.
	 */
	SOULSLIKE_API FVector ArcSlotOffset(int32 Index, int32 Count, float Radius, float Height, float Forward = -30.f);

	/**
	 * Meteor dalışı: kılıç düz değil, havaya kavis çizip hedefe dik iner. Kavisin kontrol noktası yolun
	 * ApexAt oranında, Height kadar yukarıda. Height 0 ise düz çizgi.
	 */
	SOULSLIKE_API FVector MeteorControlPoint(const FVector& Start, const FVector& Target, float Height, float ApexAt);

	// İkinci derece Bezier noktası ve yönü (Alpha 0..1)
	SOULSLIKE_API FVector BezierPoint(const FVector& A, const FVector& Control, const FVector& B, float Alpha);
	SOULSLIKE_API FVector BezierTangent(const FVector& A, const FVector& Control, const FVector& B, float Alpha);

	/** Kılıç Index ne zaman fırlar (yetenek başından itibaren sn) */
	SOULSLIKE_API float LaunchDelay(int32 Index, float SummonTime, float Interval);

	/** Yetenek ne zaman biter: son kılıçtan RiseLead sn önce (sonraki halka havalanmaya başlar), ilk kılıçtan önce değil */
	SOULSLIKE_API float FinishDelay(int32 Count, float SummonTime, float Interval, float RiseLead);

	/** Kılıç bu sonuçta kırılır mı (blok / gard kırılması / parry). Değilse hasar verir. */
	SOULSLIKE_API bool ShouldShatter(ESLHitResult Result);

	/** Kılıç bu aktörün içinden geçer mi: yok, çağıran, başka kılıç ya da atılırken dokunulmaz */
	SOULSLIKE_API bool ShouldPassThrough(const AActor* Other, const AActor* Instigator, bool bOtherIsSword,
		bool bOtherDodgingInvulnerable);
}
