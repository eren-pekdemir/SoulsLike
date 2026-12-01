// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SLPlayerHUDWidget.generated.h"

class USLStatBarWidget;

/**
 * Oyuncunun ekranı: sol üstte can ve stamina. Sade, dövüşü kapatmayan bir görünüm.
 * Değerleri her karede oyuncunun ASC'sinden okur. Widget ağacı kodda kurulur.
 */
UCLASS()
class SOULSLIKE_API USLPlayerHUDWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();

	UPROPERTY() TObjectPtr<USLStatBarWidget> HealthBar;
	UPROPERTY() TObjectPtr<USLStatBarWidget> StaminaBar;
	UPROPERTY() TObjectPtr<USLStatBarWidget> FocusBar;
};
