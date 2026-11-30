// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/SLAttackTokenSubsystem.h"

#include "Characters/SLCharacterBase.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> CVarMaxAttackers(
		TEXT("SL.AI.MaxAttackers"), 1,
		TEXT("Aynı anda saldırabilecek düşman sayısı."));

	TAutoConsoleVariable<float> CVarAttackGap(
		TEXT("SL.AI.AttackGap"), 1.0f,
		TEXT("Farklı iki düşmanın saldırısı arasındaki en kısa süre (sn)."));

	TAutoConsoleVariable<float> CVarTokenMaxHold(
		TEXT("SL.AI.TokenMaxHold"), 6.0f,
		TEXT("Jeton bundan uzun tutulursa zorla geri alınır (sn). Takılan bir saldırı herkesi kilitlemesin."));
}

USLAttackTokenSubsystem* USLAttackTokenSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<USLAttackTokenSubsystem>() : nullptr;
}

float USLAttackTokenSubsystem::Now() const
{
	return GetWorld()->GetTimeSeconds();
}

void USLAttackTokenSubsystem::Cleanup() const
{
	const float MaxHold = CVarTokenMaxHold.GetValueOnGameThread();
	const float Time = Now();
	Holders.RemoveAll([&](const FHolder& Holder)
	{
		const ASLCharacterBase* Character = Cast<ASLCharacterBase>(Holder.Actor.Get());
		const bool bGone = !Holder.Actor.IsValid() || (Character && Character->IsDead());
		const bool bTooLong = Time - Holder.AcquiredTime > MaxHold;
		if (bGone || bTooLong)
		{
			LastReleaser = Holder.Actor;
			LastReleaseTime = Time;
			return true;
		}
		return false;
	});
}

bool USLAttackTokenSubsystem::IsHolder(const AActor* Attacker) const
{
	return Holders.ContainsByPredicate([Attacker](const FHolder& Holder) { return Holder.Actor.Get() == Attacker; });
}

AActor* USLAttackTokenSubsystem::FindOtherHolder(const AActor* Me) const
{
	Cleanup();
	for (const FHolder& Holder : Holders)
	{
		if (Holder.Actor.IsValid() && Holder.Actor.Get() != Me) return Holder.Actor.Get();
	}
	return nullptr;
}

bool USLAttackTokenSubsystem::CanAcquire(const AActor* Attacker) const
{
	if (!Attacker) return false;
	Cleanup();
	if (IsHolder(Attacker)) return true;

	if (Holders.Num() >= FMath::Max(1, CVarMaxAttackers.GetValueOnGameThread())) return false;

	// Az önce başka biri saldırdıysa biraz bekle; aynı düşman art arda saldırabilir (beyni zaten bekletir)
	const bool bSomeoneElseJustAttacked = LastReleaser.Get() != Attacker
		&& Now() - LastReleaseTime < CVarAttackGap.GetValueOnGameThread();
	return !bSomeoneElseJustAttacked;
}

bool USLAttackTokenSubsystem::TryAcquire(AActor* Attacker)
{
	if (!CanAcquire(Attacker)) return false;
	if (!IsHolder(Attacker))
	{
		Holders.Add({ Attacker, Now() });
	}
	return true;
}

void USLAttackTokenSubsystem::Release(AActor* Attacker)
{
	const int32 Removed = Holders.RemoveAll([Attacker](const FHolder& Holder) { return Holder.Actor.Get() == Attacker; });
	if (Removed > 0)
	{
		LastReleaser = Attacker;
		LastReleaseTime = Now();
	}
}
