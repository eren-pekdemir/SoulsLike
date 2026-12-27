// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/SLGameMode.h"

#include "Camera/PlayerCameraManager.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLMusicSubsystem.h"
#include "Combat/SLPresentationSettings.h"
#include "Sound/SoundBase.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

void ASLGameMode::BeginPlay()
{
	Super::BeginPlay();
	USLMusicSubsystem* Music = USLMusicSubsystem::Get(this);
	USoundBase* Ambient = SLFeedbackFX::LoadKept(GetDefault<USLPresentationSettings>()->AmbientMusic);
	if (Music && Ambient) Music->PlayTrack(Ambient);
}

void ASLGameMode::NotifyPlayerDied()
{
	if (bRestarting) return;
	bRestarting = true;
	GetWorldTimerManager().SetTimer(RestartTimer, this, &ASLGameMode::BeginFade, FMath::Max(RestartDelay, 0.01f), false);
}

void ASLGameMode::BeginFade()
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeTime, FLinearColor::Black, false, /*bHoldWhenFinished*/ true);
		}
	}
	GetWorldTimerManager().SetTimer(RestartTimer, this, &ASLGameMode::ReloadLevel, FMath::Max(FadeTime, 0.01f), false);
}

void ASLGameMode::ReloadLevel()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}
