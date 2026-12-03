// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLSkillAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/SLAttributeSet.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "SLGameplayTags.h"

bool USLSkillAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)) return false;

	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!bUsesFocus) return true;
	return ASC && ASC->GetNumericAttribute(USLAttributeSet::GetFocusAttribute()) >= FocusCost;
}

void USLSkillAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (!IsActive()) return;   // saldırı başlamadı (ör. yer bitiricisine dönüştü): Focus harcanmaz

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	AActor* Avatar = GetAvatarActorFromActorInfo();

	if (bUsesFocus)
	{
		const float Focus = ASC->GetNumericAttribute(USLAttributeSet::GetFocusAttribute());
		ASC->SetNumericAttributeBase(USLAttributeSet::GetFocusAttribute(), FMath::Max(Focus - FocusCost, 0.f));
		if (ASLCharacterBase* Character = Cast<ASLCharacterBase>(Avatar)) Character->MarkFocusSpent();
	}

	if (bInvulnerable)
	{
		ASC->AddLooseGameplayTag(SLGameplayTags::State_Invulnerable);
		bInvulnerableActive = true;
	}

	if (USLCombatComponent* Combat = Avatar->FindComponentByClass<USLCombatComponent>())
	{
		TraceBeganHandle = Combat->OnWeaponTraceBegan.AddUObject(this, &USLSkillAbility::SpawnSkillSlash);
	}
	// Ekran çakması ve kamera itmesi oyuncunun anı: düşman skilinde yalnızca parıltı ve kesik
	const APawn* Pawn = Cast<APawn>(Avatar);
	USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(Avatar);
	if (Moments && Pawn && Pawn->IsPlayerControlled())
	{
		Moments->PlaySkillMoment(Avatar);
	}
}

void USLSkillAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (bInvulnerableActive)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(SLGameplayTags::State_Invulnerable);
		}
		bInvulnerableActive = false;
	}
	if (AActor* Avatar = GetAvatarActorFromActorInfo())
	{
		if (USLCombatComponent* Combat = Avatar->FindComponentByClass<USLCombatComponent>())
		{
			Combat->OnWeaponTraceBegan.Remove(TraceBeganHandle);
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void USLSkillAbility::SpawnSkillSlash()
{
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	const UStaticMeshComponent* Weapon = Character ? Character->GetWeaponMesh() : nullptr;
	const USLCombatComponent* Combat = Character ? Character->FindComponentByClass<USLCombatComponent>() : nullptr;
	FVector Mid, Dir;
	if (!SkillSlashEffect || !Weapon || !Combat || !Combat->GetBladePoint(0.5f, Mid, Dir)) return;

	const FRotator Rotation = (SkillSlashRotationOffset.Quaternion() * Weapon->GetComponentQuat()).Rotator();
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), SkillSlashEffect, Mid, Rotation, FVector(SkillSlashScale));
}
