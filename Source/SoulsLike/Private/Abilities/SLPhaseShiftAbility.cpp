// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/SLPhaseShiftAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AI/SLEnemyBrainComponent.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "SLGameplayTags.h"

const FName USLPhaseShiftAbility::PhaseAuraTag(TEXT("PhaseAura"));
const FName USLPhaseShiftAbility::BladeFlameTag(TEXT("BladeFlame"));
const FName USLPhaseShiftAbility::LineGlowParameter(TEXT("LineGlow"));
const FName USLPhaseShiftAbility::IgniteTimeParameter(TEXT("IgniteTime"));

USLPhaseShiftAbility::USLPhaseShiftAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = SLGameplayTags::Event_Boss_PhaseChange;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

void USLPhaseShiftAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ASLCharacterBase* Boss = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	if (!ASC || !Boss)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Geçiş boyunca dokunulmaz; beyin meşgul sayar (seri görevi biter, yürümez)
	ASC->AddLooseGameplayTag(SLGameplayTags::State_Invulnerable);
	ASC->AddLooseGameplayTag(SLGameplayTags::State_PhaseShift);
	bInvulnerableActive = true;

	UStaticMeshComponent* Weapon = Boss->GetWeaponMesh();
	if (WeaponAura && Weapon && !Aura.IsValid())
	{
		Aura = UNiagaraFunctionLibrary::SpawnSystemAttached(WeaponAura, Weapon, NAME_None, FVector::ZeroVector,
			FRotator::ZeroRotator, FVector(AuraScale), EAttachLocation::SnapToTarget, /*bAutoDestroy*/ false,
			ENCPoolMethod::None);
		if (Aura.IsValid()) Aura->ComponentTags.Add(PhaseAuraTag);
	}
	if (BodyAura && !BodyAuraComponent.IsValid())
	{
		BodyAuraComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(BodyAura, Boss->GetMesh(), NAME_None,
			FVector::ZeroVector, FRotator::ZeroRotator, FVector(BodyAuraScale), EAttachLocation::SnapToTarget,
			/*bAutoDestroy*/ false, ENCPoolMethod::None);
		if (BodyAuraComponent.IsValid()) BodyAuraComponent->ComponentTags.Add(PhaseAuraTag);
	}
	IgniteBlade(Boss);
	// Kıyafetteki kızıl çizgiler alevlenir (faz 2 boyunca)
	if (USkeletalMeshComponent* Mesh = Boss->GetMesh()) Mesh->SetScalarParameterValueOnMaterials(LineGlowParameter, Phase2LineGlow);

	if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(Boss))
	{
		Moments->PlayGuardBreakMoment(Boss, MomentHitStop, Boss->GetActorLocation());
	}

	if (Montage)
	{
		UAbilityTask_PlayMontageAndWait* Task =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage);
		Task->OnCompleted.AddDynamic(this, &USLPhaseShiftAbility::OnShiftFinished);
		Task->OnBlendOut.AddDynamic(this, &USLPhaseShiftAbility::OnShiftFinished);
		Task->OnInterrupted.AddDynamic(this, &USLPhaseShiftAbility::OnShiftFinished);
		Task->OnCancelled.AddDynamic(this, &USLPhaseShiftAbility::OnShiftFinished);
		Task->ReadyForActivation();
	}
	else
	{
		UAbilityTask_WaitDelay* Wait = UAbilityTask_WaitDelay::WaitDelay(this, FallbackDuration);
		Wait->OnFinish.AddDynamic(this, &USLPhaseShiftAbility::OnShiftFinished);
		Wait->ReadyForActivation();
	}
}

FVector USLPhaseShiftAbility::BladeLocalPoint(const ASLCharacterBase* Boss, float Alpha)
{
	// Kılıç izinin uçları (kılıç bileşeninin yerel uzayında); yoksa mesh'in en uzun ekseni boyunca
	const UStaticMeshComponent* Weapon = Boss ? Boss->GetWeaponMesh() : nullptr;
	if (!Weapon) return FVector::ZeroVector;
	FVector Point, Direction;
	const USLCombatComponent* Combat = Boss->FindComponentByClass<USLCombatComponent>();
	if (Combat && Combat->GetBladePoint(Alpha, Point, Direction))
	{
		return Weapon->GetComponentTransform().InverseTransformPosition(Point);
	}
	const UStaticMesh* Mesh = Weapon->GetStaticMesh();
	const FBox Bounds = Mesh ? Mesh->GetBoundingBox() : FBox(FVector(-1.f), FVector(1.f));
	const FVector Extent = Bounds.GetExtent();
	const int32 Axis = Extent.X >= Extent.Y && Extent.X >= Extent.Z ? 0 : (Extent.Y >= Extent.Z ? 1 : 2);
	FVector Local = Bounds.GetCenter();
	Local[Axis] = FMath::Lerp(Bounds.Min[Axis], Bounds.Max[Axis], Alpha);
	return Local;
}

TArray<FVector> USLPhaseShiftAbility::ComputeBladeFlamePoints(const ASLCharacterBase* Boss) const
{
	TArray<FVector> Points;
	if (!Boss || !Boss->GetWeaponMesh()) return Points;
	const int32 Count = FMath::Max(BladeFlameCount, 1);
	for (int32 i = 0; i < Count; ++i)
	{
		// Kabzaya yakın ilk nokta biraz içeride başlar, son nokta uçta
		const float Alpha = Count == 1 ? 0.5f : 0.15f + 0.85f * i / (Count - 1);
		Points.Add(BladeLocalPoint(Boss, Alpha));
	}
	return Points;
}

void USLPhaseShiftAbility::IgniteBlade(ASLCharacterBase* Boss) const
{
	UStaticMeshComponent* Weapon = Boss ? Boss->GetWeaponMesh() : nullptr;
	if (!Weapon) return;
	if (BladeOverlay)
	{
		// Uçan kılıç parlaması sürüyorsa şimdi bitsin: sonradan sönerken faz kaplamasını silmesin
		if (USLCombatComponent* Combat = Boss->FindComponentByClass<USLCombatComponent>()) Combat->ClearWeaponGlow();
		UMaterialInstanceDynamic* Glow = UMaterialInstanceDynamic::Create(BladeOverlay, Weapon);
		Glow->SetScalarParameterValue(IgniteTimeParameter, Boss->GetWorld()->GetTimeSeconds());
		Weapon->SetOverlayMaterial(Glow);
	}
	for (const FVector& Local : BladeFlame ? ComputeBladeFlamePoints(Boss) : TArray<FVector>())
	{
		UNiagaraComponent* Flame = UNiagaraFunctionLibrary::SpawnSystemAttached(BladeFlame, Weapon, NAME_None, Local,
			FRotator::ZeroRotator, FVector(BladeFlameScale), EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false,
			ENCPoolMethod::None);
		if (!Flame) continue;
		Flame->ComponentTags.Add(PhaseAuraTag);   // ölümde söner
		Flame->ComponentTags.Add(BladeFlameTag);
	}
	if (BladeIgniteBurst)
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(BladeIgniteBurst, Weapon, NAME_None, BladeLocalPoint(Boss, 0.6f),
			FRotator::ZeroRotator, FVector(BladeIgniteScale), EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ true,
			ENCPoolMethod::None);
	}
}

void USLPhaseShiftAbility::OnShiftFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLPhaseShiftAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (bInvulnerableActive)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(SLGameplayTags::State_Invulnerable);
			ASC->RemoveLooseGameplayTag(SLGameplayTags::State_PhaseShift);
		}
		bInvulnerableActive = false;

		// Faz 2: yeni seriler ve kişilik
		const AActor* Avatar = GetAvatarActorFromActorInfo();
		if (USLEnemyBrainComponent* Brain = Avatar ? Avatar->FindComponentByClass<USLEnemyBrainComponent>() : nullptr)
		{
			Brain->SetPhase(2);
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
