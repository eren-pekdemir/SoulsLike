// Fill out your copyright notice in the Description page of Project Settings.


#include "Combat/SLCombatComponent.h"

#include "Characters/SLCharacterBase.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "Abilities/SLSkillAbility.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"
#include "GameFramework/Pawn.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"


// Sets default values for this component's properties
USLCombatComponent::USLCombatComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;

	// ...
}

void USLCombatComponent::BeginWeaponTrace()
{
	HitActors.Empty();
	CaptureBladePoints(PreviousPoints);
	bTracing = true;

	PlaySwingSound();
	StartTrail();
	PlaySlash();
	OnWeaponTraceBegan.Broadcast();
}

void USLCombatComponent::PlaySlash()
{
	if (IsEnemy()) return;   // düşman saldırıları okunur kalsın: kesik yayı yalnızca oyuncuda

	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	const UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
	if (!WeaponMesh || Settings->SlashEffect.IsNull()) return;

	UNiagaraSystem* Slash = Settings->SlashEffect.LoadSynchronous();
	FVector Mid, Dir;
	if (!Slash || !GetBladePoint(0.5f, Mid, Dir)) return;

	const FRotator Rotation = (Settings->SlashRotationOffset.Quaternion() * WeaponMesh->GetComponentQuat()).Rotator();
	const float Scale = Settings->SlashScale * (IsHeavySwing() ? Settings->HeavySlashScale : 1.f);
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Slash, Mid, Rotation, FVector(Scale));
}

void USLCombatComponent::EndWeaponTrace()
{
	bTracing = false;
	StopTrail();
	OnWeaponTraceEnded.Broadcast();
}

bool USLCombatComponent::IsHeavySwing() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC) return false;
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		const USLMeleeAttackAbility* Melee = Cast<USLMeleeAttackAbility>(Spec.Ability);
		if (Melee && Spec.IsActive()) return Melee->AttackType == ESLAttackType::Heavy;
	}
	return false;
}

void USLCombatComponent::PlaySwingSound()
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const bool bHeavy = IsHeavySwing();
	const TArray<TSoftObjectPtr<USoundBase>>& Sounds = bHeavy ? Settings->HeavySwingSounds : Settings->LightSwingSounds;
	if (Sounds.IsEmpty()) return;

	// Rastgele, ama son çalan tekrar gelmesin
	int32& Last = bHeavy ? LastHeavySwing : LastLightSwing;
	int32 Index = FMath::RandRange(0, Sounds.Num() - 1);
	if (Sounds.Num() > 1 && Index == Last) Index = (Index + 1) % Sounds.Num();
	Last = Index;

	USoundBase* Sound = Sounds[Index].LoadSynchronous();
	FVector Mid, Dir;
	if (!Sound || !GetBladePoint(0.5f, Mid, Dir)) return;

	const FVector2D Pitch = Settings->SwingPitchRange;
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Mid, Settings->SwingVolume,
		FMath::FRandRange(FMath::Min(Pitch.X, Pitch.Y), FMath::Max(Pitch.X, Pitch.Y)));
}

bool USLCombatComponent::IsHeavyOrSkillSwing() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC) return false;
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		const USLMeleeAttackAbility* Melee = Cast<USLMeleeAttackAbility>(Spec.Ability);
		if (Melee && Spec.IsActive())
		{
			return Melee->AttackType == ESLAttackType::Heavy || Melee->IsA<USLSkillAbility>();
		}
	}
	return false;
}

UNiagaraComponent* USLCombatComponent::GetOrCreateTrail(bool bHeavy)
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const bool bUseHeavy = bHeavy && !Settings->HeavySwingTrail.IsNull();
	TObjectPtr<UNiagaraComponent>& Slot = bUseHeavy ? HeavyTrailComponent : LightTrailComponent;
	if (Slot) return Slot;

	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
	const TSoftObjectPtr<UNiagaraSystem>& Asset = bUseHeavy ? Settings->HeavySwingTrail : Settings->SwingTrail;
	UNiagaraSystem* System = Asset.LoadSynchronous();
	if (!WeaponMesh || !System) return nullptr;

	// Kılıç ağzına takılı, savaş boyunca yeniden kullanılır
	const FVector AnchorLocal = FMath::Lerp(BladeStart, BladeEnd, Settings->TrailBladeAlpha);
	Slot = UNiagaraFunctionLibrary::SpawnSystemAttached(System, WeaponMesh, NAME_None, AnchorLocal,
		FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false,
		/*bAutoActivate*/ false);
	return Slot;
}

void USLCombatComponent::StartTrail()
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
	if (!WeaponMesh) return;

	TrailComponent = GetOrCreateTrail(IsHeavyOrSkillSwing());
	if (!TrailComponent) return;

	const float BladeLength = (BladeEnd - BladeStart).Size() * WeaponMesh->GetComponentScale().GetMax();
	TrailComponent->SetVariableFloat(Settings->TrailWidthParameter,
		Settings->TrailWidth > 0.f ? Settings->TrailWidth : BladeLength);
	UpdateTrailDirection();
	TrailComponent->Activate(/*bReset*/ true);
}

bool USLCombatComponent::IsEnemy() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && !Pawn->IsPlayerControlled();
}

void USLCombatComponent::PlayTelegraph(bool bHeavy, bool bFirstStep)
{
	if (!IsEnemy()) return;

	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();

	// Görsel ipucu: yalnızca saldırının başında (kombonun devamı zaten görülüyor)
	if (bFirstStep && !Settings->TelegraphGlint.IsNull())
	{
		const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
		UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
		UNiagaraSystem* Glint = Settings->TelegraphGlint.LoadSynchronous();
		if (WeaponMesh && Glint)
		{
			const FVector TipLocal = FMath::Lerp(BladeStart, BladeEnd, Settings->GlintBladeAlpha);
			const float Scale = bHeavy ? Settings->GlintHeavyScale : 1.f;
			// Etkinleştirmeden önce renk: mavi = savuşturulabilir, kırmızı = savuşturulamaz (kaç)
			UNiagaraComponent* GlintComp = UNiagaraFunctionLibrary::SpawnSystemAttached(Glint, WeaponMesh, NAME_None,
				TipLocal, FRotator::ZeroRotator, FVector(Scale), EAttachLocation::KeepRelativeOffset,
				/*bAutoDestroy*/ true, ENCPoolMethod::None, /*bAutoActivate*/ false);
			if (GlintComp)
			{
				GlintComp->SetVariableLinearColor(Settings->GlintColorParameter,
					bHeavy ? Settings->GlintUnparryableColor : Settings->GlintParryableColor);
				GlintComp->Activate(/*bReset*/ true);
			}
		}
	}

	// Ses ipucu: ağır saldırı hep, hafif saldırı olasılıkla
	if (bHeavy || FMath::FRand() < Settings->AttackVoiceChance)
	{
		PlayVoice(ESLVoice::Attack);
	}
}

void USLCombatComponent::PlayVoice(ESLVoice Voice)
{
	if (!IsEnemy()) return;

	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const float Now = GetWorld()->GetTimeSeconds();
	if (Voice != ESLVoice::Death && Now - LastVoiceTime < Settings->VoiceCooldown) return;
	if (Voice == ESLVoice::Pain && FMath::FRand() >= Settings->PainVoiceChance) return;

	const TArray<TSoftObjectPtr<USoundBase>>* Sounds = nullptr;
	switch (Voice)
	{
	case ESLVoice::Attack: Sounds = &Settings->AttackVoiceSounds; break;
	case ESLVoice::Pain:   Sounds = &Settings->PainVoiceSounds;   break;
	case ESLVoice::Death:  Sounds = &Settings->DeathVoiceSounds;  break;
	}
	if (!Sounds || Sounds->IsEmpty()) return;

	int32 Index = FMath::RandRange(0, Sounds->Num() - 1);
	if (Sounds->Num() > 1 && Index == LastVoiceIndex) Index = (Index + 1) % Sounds->Num();
	LastVoiceIndex = Index;

	USoundBase* Sound = (*Sounds)[Index].LoadSynchronous();
	if (!Sound) return;

	LastVoiceTime = Now;
	const FVector2D Pitch = Settings->VoicePitchRange;
	// Ağızdan: kafaya yakın, karakterle birlikte hareket eder
	UGameplayStatics::SpawnSoundAttached(Sound, GetOwner()->GetRootComponent(), NAME_None,
		FVector(0.f, 0.f, 70.f), EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed*/ false,
		1.f, FMath::FRandRange(FMath::Min(Pitch.X, Pitch.Y), FMath::Max(Pitch.X, Pitch.Y)));
}

void USLCombatComponent::UpdateTrailDirection()
{
	if (!TrailComponent) return;
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();

	FVector Start, End, Direction;
	if (GetBladePoint(0.f, Start, Direction) && GetBladePoint(1.f, End, Direction))
	{
		TrailComponent->SetVariableVec3(Settings->TrailDirectionParameter, Direction);
		// İki noktalı izler (ör. TrailPack) kılıç ağzını bu iki noktadan çizer
		TrailComponent->SetVariableVec3(Settings->TrailStartParameter, Start);
		TrailComponent->SetVariableVec3(Settings->TrailEndParameter, End);
	}
}

void USLCombatComponent::PlayHitImpact(const FHitResult& Hit, bool bHeavy) const
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	if (Settings->HitImpactEffect.IsNull()) return;

	UNiagaraSystem* Effect = Settings->HitImpactEffect.LoadSynchronous();
	if (!Effect) return;

	const float Scale = Settings->HitImpactScale * (bHeavy ? Settings->HeavyImpactScale : 1.f);
	const FVector Location = Hit.ImpactPoint.IsNearlyZero() ? FVector(Hit.Location) : FVector(Hit.ImpactPoint);
	// Efekt çarpma yüzeyinden dışarı baksın
	const FRotator Rotation = Hit.ImpactNormal.IsNearlyZero() ? FRotator::ZeroRotator : Hit.ImpactNormal.Rotation();
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Effect, Location, Rotation, FVector(Scale));
}

void USLCombatComponent::StopTrail()
{
	// Yeni parçacık doğmaz, var olan iz kendi ömrüyle söner
	if (TrailComponent) TrailComponent->Deactivate();
}


// Called every frame
void USLCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                       FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bTracing)
	{
		TraceStep();
		UpdateTrailDirection();   // her yeni iz parçası kılıcın o anki yönünde açılır
	}
}

bool USLCombatComponent::GetBladePoint(float Alpha, FVector& OutPoint, FVector& OutBladeDirection) const
{
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	const UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
	if (!WeaponMesh) return false;

	const FTransform WeaponTransform = WeaponMesh->GetComponentTransform();
	const FVector Start = WeaponTransform.TransformPosition(BladeStart);
	const FVector End = WeaponTransform.TransformPosition(BladeEnd);
	OutPoint = FMath::Lerp(Start, End, FMath::Clamp(Alpha, 0.f, 1.f));
	OutBladeDirection = (End - Start).GetSafeNormal();
	return true;
}

void USLCombatComponent::CaptureBladePoints(TArray<FVector>& OutPoints) const
{
	OutPoints.Reset();
	ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	if (Character)
	{
		UStaticMeshComponent* WeaponMesh = Character->GetWeaponMesh();
		if (!WeaponMesh) return;
		
		if (PointCount < 2) return;
		
		FTransform WeaponTransform = WeaponMesh->GetComponentTransform();
		
		for (int32 i = 0; i < PointCount; ++i)
		{
			const float t = static_cast<float>(i) / (PointCount - 1);
			OutPoints.Add(WeaponTransform.TransformPosition(FMath::Lerp(BladeStart, BladeEnd, t)));
		}
	}
}

void USLCombatComponent::TraceStep()
{
	TArray<FVector> CurrentPoints;
	CaptureBladePoints(CurrentPoints);
	if (CurrentPoints.Num() != PreviousPoints.Num())
	{
		PreviousPoints = CurrentPoints;
		return;
	}

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(GetOwner());

	const FCollisionObjectQueryParams ObjectParams(ECC_Pawn);
	const FCollisionShape Sphere = FCollisionShape::MakeSphere(TraceRadius);

	for (int32 i = 0; i < CurrentPoints.Num(); ++i)
	{
		TArray<FHitResult> Hits;
		GetWorld()->SweepMultiByObjectType(Hits, PreviousPoints[i], CurrentPoints[i],
			FQuat::Identity, ObjectParams, Sphere, Params);

		if (bDrawDebug)
		{
			DrawDebugLine(GetWorld(), PreviousPoints[i], CurrentPoints[i], FColor::Yellow, false, 1.f);
		}

		for (const FHitResult& Hit : Hits)
		{
			AActor* Target = Hit.GetActor();
			if (!Target || HitActors.Contains(Target)) continue;

			HitActors.Add(Target);
			OnWeaponHit.Broadcast(Target, Hit);

			if (bDrawDebug)
			{
				DrawDebugSphere(GetWorld(), Hit.ImpactPoint, 15.f, 8, FColor::Red, false, 1.f);
			}
		}
	}

	PreviousPoints = CurrentPoints;
}

