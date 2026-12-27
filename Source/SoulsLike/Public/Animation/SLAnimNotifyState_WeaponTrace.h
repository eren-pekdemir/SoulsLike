// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "SLAnimNotifyState_WeaponTrace.generated.h"

UCLASS()
class SOULSLIKE_API USLAnimNotifyState_WeaponTrace : public UAnimNotifyState
{
	GENERATED_BODY()
	
public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	float GetExtraTraceRadius() const { return ExtraTraceRadius; }

private:
	// Saplama gibi ince hamlelerde kılıç izini kalınlaştırır (cm); kesikler için 0 kalsın
	UPROPERTY(EditAnywhere, Category="Trace", meta=(ClampMin="0"))
	float ExtraTraceRadius = 0.f;
};
