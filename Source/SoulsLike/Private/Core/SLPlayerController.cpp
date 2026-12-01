// Fill out your copyright notice in the Description page of Project Settings.


#include "Public/Core/SLPlayerController.h"
#include "UI/SLPlayerHUDWidget.h"

#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"

ASLPlayerController::ASLPlayerController()
{
	HUDWidgetClass = USLPlayerHUDWidget::StaticClass();
}

void ASLPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController() && HUDWidgetClass)
	{
		HUDWidget = CreateWidget<USLPlayerHUDWidget>(this, HUDWidgetClass);
		if (HUDWidget) HUDWidget->AddToViewport();
	}
	
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	
	if (Subsystem && DefaultMappingContext)
	{
		Subsystem->AddMappingContext(DefaultMappingContext,0);
	}
}
