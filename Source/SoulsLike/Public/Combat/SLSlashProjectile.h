// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SLSlashProjectile.generated.h"

class ASLCharacterBase;
class UGameplayEffect;
class UNiagaraSystem;
class UProjectileMovementComponent;
class USphereComponent;

/**
 * Parry sonrası oyuncunun havadan attığı kesik dalgası (spec 2026-12-03 flying swords).
 * Yalnızca hedefini vurur (bloklanamaz, doğrudan hasar), başka her şeyin içinden geçer.
 * Hedefe değince ya da ömrü bitince yok olur.
 */
UCLASS()
class SOULSLIKE_API ASLSlashProjectile : public AActor
{
	GENERATED_BODY()

public:
	// İçerik testleri için: kesik görseli ve çarpma efektinin yolu
	FString GetVisualPath() const { return Visual.ToString(); }
	FString GetImpactPath() const { return ImpactEffect.ToString(); }
	ASLSlashProjectile();

	// Kılıcın ortasından (silah yoksa göğüsten) hedefe bir dalga atar. Class boşsa bu sınıf kullanılır.
	static ASLSlashProjectile* FireFromBlade(ASLCharacterBase* Shooter, AActor* Victim, TSubclassOf<ASLSlashProjectile> Class,
		float InDamage, TSubclassOf<UGameplayEffect> InEffect);

	void Fire(ASLCharacterBase* InInstigator, AActor* InTarget, float InDamage, TSubclassOf<UGameplayEffect> InEffect);

	// Kesik değince: hedefin saldırısı kesilir (ölüyse dokunmaz); darbe tepkisine hasar yolu karar verir
	static void InterruptVictim(AActor* Victim);

	UPROPERTY(EditDefaultsOnly, Category = "Slash", meta = (ClampMin = "100"))
	float Speed = 2500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Slash", meta = (ClampMin = "0.1"))
	float Lifetime = 1.5f;

	// Uçan kesiğin görseli: BP'nin Class Defaults > Slash'tan istediğin Niagara kesiğini seç
	UPROPERTY(EditDefaultsOnly, Category = "Slash")
	TSoftObjectPtr<UNiagaraSystem> Visual;

	// Kesik hedefe değince çıkan efekt
	UPROPERTY(EditDefaultsOnly, Category = "Slash")
	TSoftObjectPtr<UNiagaraSystem> ImpactEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Slash", meta = (ClampMin = "0"))
	float VisualScale = 1.5f;

	// Görselin uçuş yönüne göre dönüşü: her kesik efekti farklı yöne bakabilir (ör. dik kesik için Roll 90)
	UPROPERTY(EditDefaultsOnly, Category = "Slash")
	FRotator VisualRotation = FRotator::ZeroRotator;

private:
	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void Strike();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProjectileMovementComponent> Movement;

	TWeakObjectPtr<ASLCharacterBase> SlashInstigator;
	TWeakObjectPtr<AActor> Target;
	TSubclassOf<UGameplayEffect> DamageEffect;
	float Damage = 0.f;
	bool bDone = false;
};
