// Fill out your copyright notice in the Description page of Project Settings.

#include "Combat/SLMusicSubsystem.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLHitPolish.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

USLMusicSubsystem* USLMusicSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<USLMusicSubsystem>() : nullptr;
}

void USLMusicSubsystem::PlayTrack(USoundBase* Track)
{
	if (!SLHitPolish::ShouldSwitchTrack(CurrentTrack, Track)) return;

	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	if (CurrentComponent) CurrentComponent->FadeOut(Settings->MusicCrossfadeTime, 0.f);   // biter bitmez yok olur

	CurrentTrack = Track;
	// Ses aygıtı yoksa (sunucu, test) bileşen null döner; parça yine "çalıyor" sayılır
	CurrentComponent = UGameplayStatics::CreateSound2D(this, Track, Settings->MusicVolume, 1.f, 0.f, nullptr,
		/*bPersistAcrossLevelTransition*/ false, /*bAutoDestroy*/ true);
	if (CurrentComponent) CurrentComponent->FadeIn(Settings->MusicCrossfadeTime, 1.f);
}

void USLMusicSubsystem::StopMusic()
{
	if (CurrentComponent) CurrentComponent->FadeOut(GetDefault<USLCombatFeelSettings>()->MusicFadeOutTime, 0.f);
	CurrentComponent = nullptr;
	CurrentTrack = nullptr;
}

void USLMusicSubsystem::PlayStinger(USoundBase* Stinger)
{
	if (Stinger) UGameplayStatics::PlaySound2D(this, Stinger, GetDefault<USLCombatFeelSettings>()->MusicVolume);
}
