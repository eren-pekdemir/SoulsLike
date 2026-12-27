// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SLFxTools.generated.h"

class UParticleSystem;

/**
 * İçerik betikleri (headless Python) için efekt yardımcıları. Python Cascade yayıcılarına erişemez.
 */
UCLASS()
class SOULSLIKE_API USLFxTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Sonsuz döngülü yayıcıları tek tura indirir (çarpma anı efekti bir kez patlayıp biter).
	// Değişen yayıcı sayısını döner (editör dışında 0).
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static int32 MakeParticleOneShot(UParticleSystem* System);
};
