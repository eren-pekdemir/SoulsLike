// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/SLDodgeRules.h"

ESLDodgeMove SLDodgeRules::ChooseMove(ESLDodgeMove LastMove, float LastEndTime, float Now, float ChainWindow)
{
	const bool bChained = LastMove == ESLDodgeMove::Step && Now - LastEndTime <= ChainWindow;
	return bChained ? ESLDodgeMove::Roll : ESLDodgeMove::Step;
}

float SLDodgeRules::FitMontageRate(float MontageLength, float ActiveTime)
{
	return MontageLength > 0.f && ActiveTime > 0.f ? MontageLength / ActiveTime : 1.f;
}
