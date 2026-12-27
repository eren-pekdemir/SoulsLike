// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/SLDodgeRules.h"

ESLDodgeMove SLDodgeRules::ChooseMove(ESLDodgeMove LastMove, float LastEndTime, float Now, float ChainWindow)
{
	// Adım ya da taklanın hemen ardından basış takla olur: art arda basıldıkça takla sürer
	const bool bChained = Now - LastEndTime <= ChainWindow;
	return bChained ? ESLDodgeMove::Roll : ESLDodgeMove::Step;
}

bool SLDodgeRules::FacesMoveDirection(bool bStrafing, bool bRoll)
{
	return !bStrafing || bRoll;
}

float SLDodgeRules::RollMontageRate(float MontageLength, float MoveDuration, float TravelFraction)
{
	return FitMontageRate(MontageLength * FMath::Clamp(TravelFraction, 0.f, 1.f), MoveDuration);
}

TArray<FVector2f> SLDodgeRules::RollStrengthKeys()
{
	// Doğrusal parçalar; alan = 0.55 * (1.25 + 1.15) / 2 + 0.45 * (1.15 + 0.36) / 2 = 1.0
	return { FVector2f(0.f, 1.25f), FVector2f(0.55f, 1.15f), FVector2f(1.f, 0.36f) };
}

float SLDodgeRules::FitMontageRate(float MontageLength, float ActiveTime)
{
	return MontageLength > 0.f && ActiveTime > 0.f ? MontageLength / ActiveTime : 1.f;
}
