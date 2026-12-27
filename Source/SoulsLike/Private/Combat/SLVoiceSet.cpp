// Fill out your copyright notice in the Description page of Project Settings.

#include "Combat/SLVoiceSet.h"
#include "Sound/SoundBase.h"

const TArray<TSoftObjectPtr<USoundBase>>& USLVoiceSet::Get(ESLVoice Voice) const
{
	switch (Voice)
	{
	case ESLVoice::Pain:  return Pain;
	case ESLVoice::Death: return Death;
	default:              return Attack;
	}
}
