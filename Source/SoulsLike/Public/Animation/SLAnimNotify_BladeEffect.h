// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Templates/SubclassOf.h"
#include "SLAnimNotify_BladeEffect.generated.h"

class UParticleSystem;
class USoundBase;
class UCameraShakeBase;

/**
 * Kılıcın ağzı üzerindeki bir noktada efekt ve ses çıkarır.
 * Bitiricilerde SALDIRANIN montajına konur: kılıcın kurbana girdiği / çıktığı karede kan,
 * tam yaranın olduğu yerden (kılıcın ucuna yakın) fışkırır.
 */
UCLASS(meta = (DisplayName = "SL Blade Effect"))
class SOULSLIKE_API USLAnimNotify_BladeEffect : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	virtual FString GetNotifyName_Implementation() const override;

	// Cascade efekti (ör. P_Blood_Splat_Cone)
	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<UParticleSystem> Particle;

	UPROPERTY(EditAnywhere, Category = "Effect")
	FVector Scale = FVector(1.f);

	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<USoundBase> Sound;

	// Kılıç ağzının neresi: 0 = koruma, 1 = uç. Saplamada yara uca yakındır.
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (ClampMin = "0", ClampMax = "1"))
	float BladeAlpha = 0.8f;

	// Efekt hangi yöne fışkırsın:
	// false = kılıcın girdiği yönün tersine (yaradan dışarı, saplamada doğru olan)
	// true  = kılıcın gittiği yöne (çıkarırken kılıcın peşinden)
	UPROPERTY(EditAnywhere, Category = "Effect")
	bool bSprayAlongBlade = false;

	// Kılıcın girdiği anın ağırlığı: oyuncunun kamerası sarsılır (sinematik kamerada da çalışır)
	UPROPERTY(EditAnywhere, Category = "Impact")
	TSubclassOf<UCameraShakeBase> CameraShake;

	UPROPERTY(EditAnywhere, Category = "Impact", meta = (ClampMin = "0"))
	float ShakeScale = 1.f;

	// Saldıran ve kurban bu kadar saniye donar (0 = yok). Kılıcın ete takıldığı hissi.
	UPROPERTY(EditAnywhere, Category = "Impact", meta = (ClampMin = "0", ClampMax = "0.5"))
	float HitStop = 0.f;

	// Bu karede vuruş çakması (Impact Frame, Combat Feel'deki efekt). Bitiricide kılıcın girdiği an.
	UPROPERTY(EditAnywhere, Category = "Impact")
	bool bImpactFrame = false;

private:
	void ApplyImpact(AActor* Owner, const FVector& BladePoint) const;
};
