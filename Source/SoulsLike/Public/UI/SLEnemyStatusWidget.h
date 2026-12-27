// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SLEnemyStatusWidget.generated.h"

class ASLCharacterBase;
class USLStatBarWidget;

/**
 * Düşmanın kafasının üstünde can ve denge (gard) barı.
 * Kilitliyken ya da son birkaç saniyede vurulduysa / blokladıysa görünür, sonra yavaşça kaybolur.
 * Denge kritik seviyeye inince renk değişir: oyuncuya "ağır vuruş zamanı" der.
 */
UCLASS()
class SOULSLIKE_API USLEnemyStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetEnemy(ASLCharacterBase* InEnemy);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	bool IsLockedByPlayer() const;

	UPROPERTY() TObjectPtr<USLStatBarWidget> HealthBar;
	UPROPERTY() TObjectPtr<USLStatBarWidget> GuardBar;

	TWeakObjectPtr<ASLCharacterBase> Enemy;
	mutable TWeakObjectPtr<const class USLLockOnComponent> CachedLock;
	float LastHealth = -1.f;
	float LastGuard = -1.f;
	float LastChangeTime = -100.f;
};
