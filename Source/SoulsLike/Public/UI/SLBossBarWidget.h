// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SLBossBarWidget.generated.h"

class ASLCharacterBase;
class UTextBlock;
class USLStatBarWidget;

/**
 * Ekranın üst ortasında boss barı: ad, can (gecikmeli iz) ve altında ince gard barı.
 * Widget ağacı kodda kurulur. Boss ölünce yavaşça solar.
 */
UCLASS()
class SOULSLIKE_API USLBossBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetBoss(ASLCharacterBase* InBoss, const FText& InName);
	bool HasBoss() const { return Boss.IsValid(); }
	const USLStatBarWidget* GetGuardBar() const { return GuardBar; }
	const USLStatBarWidget* GetHealthBar() const { return HealthBar; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();

	UPROPERTY() TObjectPtr<UTextBlock> NameText;
	UPROPERTY() TObjectPtr<USLStatBarWidget> HealthBar;
	UPROPERTY() TObjectPtr<USLStatBarWidget> GuardBar;

	TWeakObjectPtr<ASLCharacterBase> Boss;
	float Opacity = 0.f;
};
