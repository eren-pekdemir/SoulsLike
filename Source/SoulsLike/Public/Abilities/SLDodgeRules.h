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
	 * Bu basış adım mı takla mı? Son hareket adımsa ve bitişinden bu yana ChainWindow saniye
	 * geçmediyse takla; yoksa adım. Takla taklaya bağlanmaz.
	 */
	SOULSLIKE_API ESLDodgeMove ChooseMove(ESLDodgeMove LastMove, float LastEndTime, float Now, float ChainWindow);

	/** Animasyonu hareket süresine sığdıran oynatma hızı (uzunluk / süre); biri 0 ise 1. */
	SOULSLIKE_API float FitMontageRate(float MontageLength, float ActiveTime);
}
