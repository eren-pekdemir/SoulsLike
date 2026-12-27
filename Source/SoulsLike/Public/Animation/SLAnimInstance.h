// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "SLAnimInstance.generated.h"

class UBlendSpace;

UCLASS()
class SOULSLIKE_API USLAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	
	virtual void NativeInitializeAnimation() override;

	// Bu örnekteki Blend Space Player düğümlerine karakterin blend space'lerini verir (1D: serbest, 2D: kilitli).
	// Değişen düğüm sayısını döndürür.
	static int32 ApplyBlendSpacesToNodes(UAnimInstance* Instance, UBlendSpace* Free, UBlendSpace* Strafe);
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	
protected:
	UPROPERTY(BlueprintReadOnly, Category = "Movement")
	float GroundSpeed = 0.f;
	
	UPROPERTY(BlueprintReadOnly, Category = "Movement")
	float Direction = 0.f;
	
	UPROPERTY(BlueprintReadOnly, Category = "Movement")
	bool bIsMoving = false;
	
	UPROPERTY(BlueprintReadOnly, Category = "Movement")
	bool bIsFalling = false;
	
	UPROPERTY(BlueprintReadOnly, Category = "Movement")
	bool bIsStrafing = false;

	// Yürüme blend space'leri: karakter verirse onunki (oyuncu tek el), yoksa ABP'deki varsayılan (iki el).
	// ABP'deki Blend Space Player düğümlerinin "Blend Space" alanı bunlara bağlanır.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<UBlendSpace> FreeBlendSpace;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<UBlendSpace> StrafeBlendSpace;

private:
	// Adım sesi: yerde, montajsız yürürken alınan yola göre (Project Settings -> SoulsLike Presentation)
	void UpdateFootsteps(const ACharacter* Character, float DeltaSeconds);
	float FootstepTravelled = 0.f;
	int32 LastFootstep = INDEX_NONE;
	bool bLeftFoot = false;

	
};
