// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLDashAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLGhostTrailActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "SLGameplayTags.h"
#include "TimerManager.h"

const FName USLDashAbility::RootMotionName(TEXT("SLDash"));

USLDashAbility::USLDashAbility()
{
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Dodging);
	SetAssetTags(FGameplayTagContainer(SLGameplayTags::Ability_Dodge));
	CancelAbilitiesWithTag.AddTag(SLGameplayTags::Ability_Attack);
}

void USLDashAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Kaçışın montaj akışını atla: doğrudan temel yetenekten başla
	USLGameplayAbility::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	ASLCharacterBase* Character = Cast<ASLCharacterBase>(ActorInfo->AvatarActor.Get());
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();

	// Saldırının ortasından atılıyorsa saldırıyı temizce bitir
	const FGameplayTagContainer AttackTags(SLGameplayTags::Ability_Attack);
	ASC->CancelAbilities(&AttackTags, nullptr, this);

	// Yön: girdi yoksa geri adım
	FVector Input = Character->GetDodgeInput();
	Input.Z = 0.f;
	const bool bHasInput = Input.Normalize();
	const FVector Dir = bHasInput ? Input : -Character->GetActorForwardVector().GetSafeNormal2D();
	const float Distance = bHasInput ? Feel->DashDistance : Feel->BackstepDistance;
	const float Duration = FMath::Max(Feel->DashDuration, 0.05f);

	// Kilitsizken gittiği yöne döner; kilitliyken hedefe bakmaya devam eder (yan/geri atılma)
	if (bHasInput && !Character->IsStrafing())
	{
		Character->SetActorRotation(Dir.Rotation());
	}

	TSharedPtr<FRootMotionSource_ConstantForce> Force = MakeShared<FRootMotionSource_ConstantForce>();
	Force->InstanceName = RootMotionName;
	Force->AccumulateMode = ERootMotionAccumulateMode::Override;
	Force->Priority = 10;
	Force->Force = Dir * (Distance / Duration);
	Force->Duration = Duration;
	Force->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	Force->FinishVelocityParams.SetVelocity = Dir * 150.f;   // durup kalmasın, hafif süzülsün
	Character->GetCharacterMovement()->ApplyRootMotionSource(Force);

	// Görüntü: yönlü adım montajı (InPlace), hızlı
	if (DirectionalMontages.Num() == 8)
	{
		int32 Index = 4;
		if (bHasInput)
		{
			const float Angle = FMath::FindDeltaAngleDegrees(Character->GetActorRotation().Yaw, Dir.Rotation().Yaw);
			Index = (FMath::RoundToInt(Angle / 45.f) + 8) % 8;
		}
		if (UAnimMontage* Montage = DirectionalMontages[Index])
		{
			UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
				this, NAME_None, Montage, Feel->DashMontageRate, NAME_None, /*bStopWhenAbilityEnds*/ false);
			Task->ReadyForActivation();
		}
	}

	// Dokunulmazlık
	ASC->AddLooseGameplayTag(SLGameplayTags::State_Invulnerable);
	bInvulnerable = true;
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.SetTimer(InvulnerableTimer, FTimerDelegate::CreateUObject(this, &USLDashAbility::EndInvulnerability),
		FMath::Max(Feel->DashInvulnerableTime, 0.01f), false);

	// Hayalet izi
	GhostsLeft = Feel->GhostCount;
	SpawnGhost();
	if (GhostsLeft > 0)
	{
		Timers.SetTimer(GhostTimer, FTimerDelegate::CreateUObject(this, &USLDashAbility::SpawnGhost),
			FMath::Max(Feel->GhostInterval, 0.01f), true);
	}

	Timers.SetTimer(FinishTimer, FTimerDelegate::CreateUObject(this, &USLDashAbility::FinishDash),
		Duration + Feel->DashRecovery, false);
}

void USLDashAbility::SpawnGhost()
{
	if (GhostsLeft <= 0)
	{
		GetWorld()->GetTimerManager().ClearTimer(GhostTimer);
		return;
	}
	--GhostsLeft;
	ASLGhostTrailActor::SpawnFrom(Cast<ACharacter>(GetAvatarActorFromActorInfo()));
}

void USLDashAbility::EndInvulnerability()
{
	if (!bInvulnerable) return;
	bInvulnerable = false;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(SLGameplayTags::State_Invulnerable);
	}
}

void USLDashAbility::FinishDash()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLDashAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (const UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		Timers.ClearTimer(GhostTimer);
		Timers.ClearTimer(InvulnerableTimer);
		Timers.ClearTimer(FinishTimer);
	}
	EndInvulnerability();
	USLGameplayAbility::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
