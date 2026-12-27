// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SLLockDotWidget.generated.h"

/**
 * Kilit göstergesi: kilitli düşmanın göğsünde küçük bir elmas.
 * Sahibi oyuncunun kilit hedefiyse görünür.
 */
UCLASS()
class SOULSLIKE_API USLLockDotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetOwnerActor(AActor* InOwner) { OwnerActor = InOwner; SetRenderOpacity(0.f); }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	TWeakObjectPtr<AActor> OwnerActor;
	TWeakObjectPtr<const class USLLockOnComponent> CachedLock;
};
