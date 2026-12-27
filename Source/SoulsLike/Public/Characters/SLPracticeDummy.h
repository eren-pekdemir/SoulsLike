// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Characters/SLCharacterBase.h"
#include "SLPracticeDummy.generated.h"

/**
 * Skill galerisindeki alıştırma kuklası: boss oyuncu yokken hamlesini buna yapar.
 * Yapay zekası yok, yerinde durur; vuruşları (iz, kıvılcım, ses) alır ama ölmez: can hemen dolar.
 */
UCLASS()
class SOULSLIKE_API ASLPracticeDummy : public ASLCharacterBase
{
	GENERATED_BODY()

public:
	ASLPracticeDummy();

	virtual void HandleDamage(float Damage, AActor* DamageInstigator) override;

	USkeletalMeshComponent* GetHead() const { return Head; }

protected:
	// Parçalı gövdelerin kafası (ör. SK_Guard_Head); gövdenin pozunu izler (LinkMeshParts)
	UPROPERTY(VisibleAnywhere, Category = "Dummy")
	TObjectPtr<USkeletalMeshComponent> Head;
};
