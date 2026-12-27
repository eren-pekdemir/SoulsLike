// Fill out your copyright notice in the Description page of Project Settings.

#include "Combat/SLFeedbackFX.h"

#include "Engine/HitResult.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLVoiceSet.h"
#include "Combat/SLEffectTheme.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/GCObject.h"

namespace SLFeedbackFXKeepAlive
{
	// Oyun sırasında yüklenen efekt/sesleri çöp toplayıcıya karşı tutar (oturum boyunca, sayısı az)
	class FKeptAssets final : public FGCObject
	{
	public:
		TSet<TObjectPtr<UObject>> Assets;

		virtual void AddReferencedObjects(FReferenceCollector& Collector) override
		{
			Collector.AddReferencedObjects(Assets);
		}

		virtual FString GetReferencerName() const override { return TEXT("SLFeedbackFX::KeptAssets"); }
	};

	FKeptAssets& Get()
	{
		static FKeptAssets Kept;
		return Kept;
	}
}

void SLFeedbackFX::Keep(UObject* Asset)
{
	if (Asset) SLFeedbackFXKeepAlive::Get().Assets.Add(Asset);
}

bool SLFeedbackFX::IsKept(const UObject* Asset)
{
	return Asset && SLFeedbackFXKeepAlive::Get().Assets.Contains(Asset);
}

int32 SLFeedbackFX::PickNoRepeat(int32 Count, int32 LastIndex, int32 Roll)
{
	if (Count <= 0) return INDEX_NONE;
	const int32 Index = FMath::Clamp(Roll, 0, Count - 1);
	return Count > 1 && Index == LastIndex ? (Index + 1) % Count : Index;
}

USoundBase* SLFeedbackFX::LoadNoRepeat(const TArray<TSoftObjectPtr<USoundBase>>& Sounds, int32& InOutLastIndex)
{
	const int32 Index = PickNoRepeat(Sounds.Num(), InOutLastIndex, FMath::RandRange(0, FMath::Max(Sounds.Num() - 1, 0)));
	if (Index == INDEX_NONE) return nullptr;
	InOutLastIndex = Index;
	return LoadKept(Sounds[Index]);
}

const TArray<TSoftObjectPtr<USoundBase>>& SLFeedbackFX::ResolveVoice(const USLVoiceSet* Set, ESLVoice Voice,
	const USLCombatFeelSettings* Global)
{
	if (Set && !Set->Get(Voice).IsEmpty()) return Set->Get(Voice);
	switch (Voice)
	{
	case ESLVoice::Pain:  return Global->PainVoiceSounds;
	case ESLVoice::Death: return Global->DeathVoiceSounds;
	default:              return Global->AttackVoiceSounds;
	}
}

TSoftObjectPtr<UNiagaraSystem> SLFeedbackFX::ResolveTrail(const USLEffectTheme* Theme,
	const USLCombatFeelSettings* Global, bool bHeavy)
{
	if (Theme)
	{
		if (bHeavy && !Theme->HeavySwingTrail.IsNull()) return Theme->HeavySwingTrail;
		if (!Theme->SwingTrail.IsNull()) return Theme->SwingTrail;
	}
	if (!Global) return nullptr;
	if (bHeavy && !Global->HeavySwingTrail.IsNull()) return Global->HeavySwingTrail;
	return Global->SwingTrail;
}

TSoftObjectPtr<UFXSystemAsset> SLFeedbackFX::ResolveImpact(const USLEffectTheme* Theme,
	const USLCombatFeelSettings* Global)
{
	if (Theme && !Theme->HitImpactEffect.IsNull()) return Theme->HitImpactEffect;
	return Global ? Global->HitImpactEffect : nullptr;
}

FRotator SLFeedbackFX::ImpactRotation(const FVector& SweepDelta, const FVector& ImpactNormal)
{
	const FVector Slash = SweepDelta.GetSafeNormal();
	const FVector Normal = ImpactNormal.GetSafeNormal();
	if (Slash.IsZero()) return Normal.IsZero() ? FRotator::ZeroRotator : Normal.Rotation();
	if (Normal.IsZero() || FMath::Abs(Slash | Normal) > 0.99f) return Slash.Rotation();
	return FRotationMatrix::MakeFromXZ(Slash, Normal).Rotator();
}

FVector SLFeedbackFX::BloodAnchor(const FVector& Impact, const FVector& BoneLocation, float BodyRadius)
{
	return BoneLocation + (Impact - BoneLocation).GetClampedToMaxSize(FMath::Max(BodyRadius, 0.f));
}

FVector SLFeedbackFX::BloodDirection(const FVector& SweepDelta, const FVector& Outward, float AlongCut)
{
	const FVector Out = Outward.GetSafeNormal();
	const FVector Cut = SweepDelta.GetSafeNormal();
	const FVector Dir = (Out + Cut * AlongCut).GetSafeNormal();
	return Dir.IsZero() ? (Out.IsZero() ? FVector::UpVector : Out) : Dir;
}

float SLFeedbackFX::FlashAlpha(float Elapsed, float Duration)
{
	if (Duration <= 0.f || Elapsed <= 0.f || Elapsed >= Duration) return 0.f;
	const float Peak = Duration * 0.2f;
	return Elapsed < Peak ? Elapsed / Peak : 1.f - (Elapsed - Peak) / (Duration - Peak);
}

bool SLFeedbackFX::ShouldPlayHeavyGround(bool bAttackerIsBoss, bool bAttackerIsPlayer, ESLAttackType AttackType)
{
	return (bAttackerIsBoss || bAttackerIsPlayer) && AttackType == ESLAttackType::Heavy;
}

FVector SLFeedbackFX::ImpactLocation(const FHitResult& Hit)
{
	return Hit.ImpactPoint.IsNearlyZero() ? FVector(Hit.Location) : FVector(Hit.ImpactPoint);
}

bool SLFeedbackFX::IsLoopingEffect(const UFXSystemAsset* Effect)
{
	if (const UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(Effect)) return Niagara->IsLooping();
	if (const UParticleSystem* Cascade = Cast<UParticleSystem>(Effect)) return Cascade->IsLooping();
	return false;
}

UFXSystemComponent* SLFeedbackFX::SpawnAt(const UObject* WorldContext, UFXSystemAsset* Effect,
	const FVector& Location, const FRotator& Rotation, float Scale)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!Effect || !World) return nullptr;

	if (UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(Effect))
	{
		return UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Niagara, Location, Rotation, FVector(Scale));
	}
	if (UParticleSystem* Cascade = Cast<UParticleSystem>(Effect))
	{
		return UGameplayStatics::SpawnEmitterAtLocation(World, Cascade, Location, Rotation, FVector(Scale));
	}
	return nullptr;
}
