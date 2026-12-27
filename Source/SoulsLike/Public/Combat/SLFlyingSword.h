// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SLFlyingSword.generated.h"

class UCameraShakeBase;

class ASLCharacterBase;
class UFXSystemAsset;
class UFXSystemComponent;
class UGameplayEffect;
class UMaterialInterface;
class UPointLightComponent;
class UParticleSystemComponent;
class UProjectileMovementComponent;
class USLBladeSocketComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Boss'un baş üstünde çağırdığı, sonra oyuncuya fırlattığı kılıç (spec 2026-12-03 flying swords).
 * Atılan (dokunulmaz) oyuncunun içinden geçer; blok/parry'de kırılır ("ting"), isabette hasar verir.
 * Sonucu vurulan karakter verir (ResolveHit); saldıran olarak kılıcın kendisi verilir: yön kılıcın
 * geldiği yerden hesaplanır ve tek kılıcın savuşturulması boss'u sendeletmez.
 */
UCLASS()
class SOULSLIKE_API ASLFlyingSword : public AActor
{
	GENERATED_BODY()

public:
	ASLFlyingSword();

	void Init(ASLCharacterBase* InInstigator, UStaticMesh* BladeMesh, const FVector& BladeStart,
		const FVector& BladeEnd, float InDamage, TSubclassOf<UGameplayEffect> InDamageEffect);

	// Yuvadan kopar, hedefe dön ve düz çizgide uç
	void Launch(const FVector& TargetLocation);

	bool IsLaunched() const { return bLaunched; }

	UStaticMeshComponent* GetBlade() const { return Blade; }
	UPointLightComponent* GetGlowLight() const { return GlowLight; }
	UFXSystemComponent* GetFlightFX() const { return FlightFX; }

	// --- Görünüş (BP alt sınıfında ayarlanır) ---
	// Boss'un kılıcına göre büyüklük
	UPROPERTY(EditDefaultsOnly, Category = "Look", meta = (ClampMin = "0.1"))
	float BladeScale = 1.f;

	// Kılıcın üstüne bindirilen ışıyan materyal (kırmızı parlama)
	UPROPERTY(EditDefaultsOnly, Category = "Look")
	TObjectPtr<UMaterialInterface> GlowMaterial;

	// Uçarken kılıcı saran efekt (meteor ateşi); fırlayınca başlar
	UPROPERTY(EditDefaultsOnly, Category = "Look")
	TObjectPtr<UFXSystemAsset> FlightEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Look", meta = (ClampMin = "0"))
	float FlightEffectScale = 1.f;

	// Çarpınca (boş: boss temasının vuruş efekti)
	UPROPERTY(EditDefaultsOnly, Category = "Look")
	TObjectPtr<UFXSystemAsset> ImpactEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Look", meta = (ClampMin = "0"))
	float ImpactScale = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "Sword", meta = (ClampMin = "100"))
	float Speed = 2600.f;

	// Meteor dalışı: kılıç havaya bu kadar (cm) kavis çizip hedefe dik iner. 0 = düz çizgi.
	UPROPERTY(EditDefaultsOnly, Category = "Sword", meta = (ClampMin = "0"))
	float MeteorHeight = 0.f;

	// Kavisin tepesi yolun neresinde (0 = başta, 1 = hedefte); büyüdükçe iniş dikleşir
	UPROPERTY(EditDefaultsOnly, Category = "Sword", meta = (ClampMin = "0.1", ClampMax = "0.95"))
	float MeteorApexAt = 0.65f;

	virtual void Tick(float DeltaSeconds) override;

	// Fırladıktan sonra hiçbir şeye değmezse (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Sword", meta = (ClampMin = "0.1"))
	float Lifetime = 4.f;

	// Block'lanınca oyuncunun kamerası sarsılır (normal block'taki sarsıntı)
	UPROPERTY(EditDefaultsOnly, Category = "Sword")
	TSubclassOf<UCameraShakeBase> BlockShake;

	UPROPERTY(EditDefaultsOnly, Category = "Sword", meta = (ClampMin = "0"))
	float BlockShakeScale = 1.f;

	// Block'lanınca savunan bu kadar geri kayar (cm). Parry animasyonu yerinde durduğu için belirgin olmalı.
	UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0"))
	float BlockPushDistance = 90.f;

	// Hedefe isabet: block/parry'de kırılır (savunan geri kayar, kamera sarsılır), yoksa hasar verir
	void Strike(ASLCharacterBase* Target, const FHitResult& Hit);

private:
	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnStopped(const FHitResult& Hit);

	void Shatter(const FVector& Location);
	void SpawnFlightEffect();
	void StartStraightFlight(const FVector& Direction);

	// Meteor kavisi (Launch'ta bir kez hesaplanır; hedef o anki yerinde kalır, kaçılabilir)
	FVector CurveStart = FVector::ZeroVector;
	FVector CurveControl = FVector::ZeroVector;
	FVector CurveEnd = FVector::ZeroVector;
	float CurveDuration = 0.f;
	float CurveElapsed = 0.f;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Blade;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProjectileMovementComponent> Movement;

	// Kılıcın çevresine kırmızı ışık (renk ve şiddet BP'de)
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> GlowLight;

	UPROPERTY()
	TObjectPtr<UFXSystemComponent> FlightFX;

	UPROPERTY()
	TObjectPtr<USLBladeSocketComponent> BladeSockets;

	UPROPERTY()
	TObjectPtr<UParticleSystemComponent> Trail;

	TWeakObjectPtr<ASLCharacterBase> SwordInstigator;
	TSubclassOf<UGameplayEffect> DamageEffect;
	float Damage = 0.f;
	bool bLaunched = false;
	bool bDone = false;
};
