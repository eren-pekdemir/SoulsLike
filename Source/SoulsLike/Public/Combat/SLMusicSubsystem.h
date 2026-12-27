// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SLMusicSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

/**
 * Dövüş müziği: tek parça çalar, yenisi gelince çapraz geçiş yapar (aynı parça baştan başlamaz).
 * Boss savaşa girince faz parçası, 2. fazda sonraki parça, ölünce söner ve zafer vurgusu çalar.
 * Süreler ve ses düzeyi Combat Feel -> Music.
 */
UCLASS()
class SOULSLIKE_API USLMusicSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static USLMusicSubsystem* Get(const UObject* WorldContext);

	// Parça farklıysa eskisi söner, yenisi yükselir. Null: bir şey değişmez.
	void PlayTrack(USoundBase* Track);

	// Çalan parça söner
	void StopMusic();

	// Tek seferlik vurgu (zafer vb.), müziğin üstüne
	void PlayStinger(USoundBase* Stinger);

	const USoundBase* GetCurrentTrack() const { return CurrentTrack; }

private:
	UPROPERTY()
	TObjectPtr<UAudioComponent> CurrentComponent;

	UPROPERTY()
	TObjectPtr<USoundBase> CurrentTrack;
};
