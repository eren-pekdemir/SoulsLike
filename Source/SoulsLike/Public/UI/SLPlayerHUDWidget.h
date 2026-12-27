// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SLPlayerHUDWidget.generated.h"

class USLStatBarWidget;
class USLBossBarWidget;
class UTextBlock;
class UVerticalBox;

/**
 * Oyuncunun ekranı: sol altta can ve stamina. Sade, dövüşü kapatmayan bir görünüm.
 * Değerleri her karede oyuncunun ASC'sinden okur. Widget ağacı kodda kurulur.
 */
UCLASS()
class SOULSLIKE_API USLPlayerHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	const USLStatBarWidget* GetHealthBar() const { return HealthBar; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();

	UPROPERTY() TObjectPtr<USLStatBarWidget> HealthBar;
	UPROPERTY() TObjectPtr<USLStatBarWidget> StaminaBar;
	UPROPERTY() TObjectPtr<USLStatBarWidget> FocusBar;
	UPROPERTY() TObjectPtr<USLBossBarWidget> BossBar;
	UPROPERTY() TObjectPtr<UVerticalBox> Banner;
	UPROPERTY() TObjectPtr<UTextBlock> BannerTitle;
	UPROPERTY() TObjectPtr<UTextBlock> BannerSubtitle;

	// Ortadaki ad kartı (boss girişi / zafer): sinema alt sisteminden okunur
	void BuildBanner(class UCanvasPanel* Canvas);
	void UpdateBanner();

	// Savaşa giren bossu arar (yarım saniyede bir), bulunca boss barına verir
	void UpdateBossBar(float DeltaTime);
	float BossSearchCooldown = 0.f;
};
