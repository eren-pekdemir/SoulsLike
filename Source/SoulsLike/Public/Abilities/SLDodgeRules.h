// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

// Kaçışın iki hali: kısa adım ya da (adımın hemen ardından) takla
enum class ESLDodgeMove : uint8
{
	Step,
	Roll
};

namespace SLDodgeRules
{
	/**
	 * Bu basış adım mı takla mı? Son hareketin (adım ya da takla) bitişinden bu yana ChainWindow
	 * saniye geçmediyse takla; yoksa adım. Art arda basıldıkça takla sürer.
	 */
	SOULSLIKE_API ESLDodgeMove ChooseMove(ESLDodgeMove LastMove, float LastEndTime, float Now, float ChainWindow);

	/** Animasyonu hareket süresine sığdıran oynatma hızı (uzunluk / süre); biri 0 ise 1. */
	SOULSLIKE_API float FitMontageRate(float MontageLength, float ActiveTime);

	/** Kaçarken gittiği yöne dönsün mü? Kilitsizken her zaman; kilitliyken yalnızca takla (ileri yuvarlanır). */
	SOULSLIKE_API bool FacesMoveDirection(bool bStrafing, bool bRoll);

	/** Takla montajının hızı: animasyonun yuvarlanan kısmı (TravelFraction) hareket süresine sığar. */
	SOULSLIKE_API float RollMontageRate(float MontageLength, float MoveDuration, float TravelFraction);

	/** Takla hızının zamana göre gücü (x: 0-1 ilerleme, y: güç); ortalaması 1, sonda yavaşlar. */
	SOULSLIKE_API TArray<FVector2f> RollStrengthKeys();
}
