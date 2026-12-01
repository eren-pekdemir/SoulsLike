// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SLPlayerController.generated.h"

class UInputMappingContext;
class USLPlayerHUDWidget;
/**
 * 
 */
UCLASS()
class SOULSLIKE_API ASLPlayerController : public APlayerController
{
	GENERATED_BODY()
protected:
	
	virtual void BeginPlay() override;
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	// Ekran: can ve stamina. Varsayılan C++ sınıfı yeterli; görünüm değişecekse bir alt sınıf verilebilir.
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<USLPlayerHUDWidget> HUDWidgetClass;

	UPROPERTY()
	TObjectPtr<USLPlayerHUDWidget> HUDWidget;

public:
	ASLPlayerController();
	
	
	
};
