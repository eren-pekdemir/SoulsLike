// Fill out your copyright notice in the Description page of Project Settings.


#include "Combat/SLCombatComponent.h"

#include "Characters/SLCharacterBase.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"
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
}

void USLCombatComponent::EndWeaponTrace()
{
	bTracing = false;
	StopTrail();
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

void USLCombatComponent::StartTrail()
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
	if (!WeaponMesh || Settings->SwingTrail.IsNull()) return;

	if (!TrailComponent)
	{
		UNiagaraSystem* System = Settings->SwingTrail.LoadSynchronous();
		if (!System) return;

		// Kılıç ağzına takılı, savaş boyunca yeniden kullanılır
		const FVector AnchorLocal = FMath::Lerp(BladeStart, BladeEnd, Settings->TrailBladeAlpha);
		TrailComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(System, WeaponMesh, NAME_None, AnchorLocal,
			FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false,
			/*bAutoActivate*/ false);
		if (!TrailComponent) return;
	}

	const float BladeLength = (BladeEnd - BladeStart).Size() * WeaponMesh->GetComponentScale().GetMax();
	TrailComponent->SetVariableFloat(Settings->TrailWidthParameter,
		Settings->TrailWidth > 0.f ? Settings->TrailWidth : BladeLength);
	UpdateTrailDirection();
	TrailComponent->Activate(/*bReset*/ true);
}

void USLCombatComponent::UpdateTrailDirection()
{
	FVector Point, Direction;
	if (TrailComponent && GetBladePoint(0.5f, Point, Direction))
	{
		TrailComponent->SetVariableVec3(GetDefault<USLCombatFeelSettings>()->TrailDirectionParameter, Direction);
	}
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

