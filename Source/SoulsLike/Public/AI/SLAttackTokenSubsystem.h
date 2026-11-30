// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SLAttackTokenSubsystem.generated.h"

/**
 * Saldırı jetonu: aynı anda kaç düşmanın saldırabileceğini sınırlar (adalet kuralı).
 * Saldırmak isteyen düşman önce jeton alır, saldırı bitince bırakır.
 * Farklı iki düşmanın saldırısı arasında en az MinGap saniye geçer: oyuncu iki yerden aynı anda darbe yemez.
 * Ayar (konsol): SL.AI.MaxAttackers, SL.AI.AttackGap, SL.AI.TokenMaxHold
 */
UCLASS()
class SOULSLIKE_API USLAttackTokenSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static USLAttackTokenSubsystem* Get(const UObject* WorldContext);

	// Şu an jeton alabilir mi (almaz, sadece bakar)
	bool CanAcquire(const AActor* Attacker) const;

	// Jeton al. Zaten sendeyse true.
	bool TryAcquire(AActor* Attacker);

	void Release(AActor* Attacker);

	bool IsHolder(const AActor* Attacker) const;

	// Jetonu tutan başka bir düşman (yoksa nullptr): bekleyen onun karşı tarafına geçer
	AActor* FindOtherHolder(const AActor* Me) const;

private:
	struct FHolder
	{
		TWeakObjectPtr<AActor> Actor;
		float AcquiredTime = 0.f;
	};

	// Ölmüş, silinmiş ya da jetonu fazla uzun tutanları çıkarır
	void Cleanup() const;
	float Now() const;

	mutable TArray<FHolder> Holders;

	// Son bırakan ve zamanı: başka bir düşman ancak boşluk geçince alabilir
	mutable TWeakObjectPtr<AActor> LastReleaser;
	mutable float LastReleaseTime = -1000.f;
};
