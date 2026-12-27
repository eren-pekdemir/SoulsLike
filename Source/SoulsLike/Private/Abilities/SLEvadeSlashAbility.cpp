// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/SLEvadeSlashAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLAbilityQuery.h"
#include "Abilities/SLAirSlamAbility.h"
#include "Abilities/SLBlockAbility.h"
#include "Abilities/SLFinisherAbility.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Combat/SLDamage.h"
#include "Combat/SLSlashProjectile.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "SLGameplayTags.h"
#include "TimerManager.h"

USLEvadeSlashAbility::USLEvadeSlashAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = SLGameplayTags::Event_EvadeSlash;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);

	// Havadayken vurulmaz ve başka saldırı başlamaz
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Attacking);
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Invulnerable);
}

float USLEvadeSlashAbility::LaunchSpeed(float Height, float Gravity)
{
	return FMath::Sqrt(FMath::Max(2.f * Gravity * Height, 0.f));
}

bool USLEvadeSlashAbility::IsContentReady() const
{
	return AirMontage && LandMontage && SlashClass && DamageEffect;
}

void USLEvadeSlashAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	EvadeTarget = TriggerEventData ? const_cast<AActor*>(TriggerEventData->Instigator.Get()) : nullptr;
	if (!Character || !EvadeTarget.IsValid() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	bLanded = false;
	SLAbilityQuery::CancelActive(GetAbilitySystemComponentFromActorInfo(), USLBlockAbility::StaticClass());

	// Düşmana dön, girdiyi kapat: yol fizikte
	const FVector ToTarget = (EvadeTarget->GetActorLocation() - Character->GetActorLocation()).GetSafeNormal2D();
	if (!ToTarget.IsNearlyZero()) Character->SetActorRotation(ToTarget.Rotation());
	LockMoveInput(true);

	// Yerinde havalan
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	GroundZ = Character->GetActorLocation().Z;
	Move->SetMovementMode(MOVE_Falling);
	Move->Velocity = FVector(0.f, 0.f, LaunchSpeed(RiseHeight, -Move->GetGravityZ()));

	// Havadaki savuruş, dalga anına denk gelecek hızda
	if (AirMontage)
	{
		const float AirRate = AnimSlashTime / FMath::Max(SlashTime, 0.05f);
		UAbilityTask_PlayMontageAndWait* Task =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, AirMontage, AirRate);
		Task->ReadyForActivation();
	}

	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.SetTimer(WaveTimer, this, &USLEvadeSlashAbility::FireWave, SlashTime, false);
	Timers.SetTimer(DiveTimer, this, &USLEvadeSlashAbility::BeginDive, DiveStartTime, false);
	Timers.SetTimer(LandTimer, this, &USLEvadeSlashAbility::LandAndStrike, DiveStartTime + DiveDuration, false);
}

void USLEvadeSlashAbility::FireWave()
{
	ASLSlashProjectile::FireFromBlade(Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo()), EvadeTarget.Get(), SlashClass,
		SlashDamage, DamageEffect);
}

void USLEvadeSlashAbility::BeginDive()
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character || !EvadeTarget.IsValid()) return;

	// Düşmanın önüne, kalkış zeminine dal
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	const FVector From = Character->GetActorLocation();
	const FVector Land = USLAirSlamAbility::DiveLandingPoint(From, EvadeTarget->GetActorLocation(), StopDistance, GroundZ);
	Move->SetMovementMode(MOVE_Falling);
	Move->Velocity = USLAirSlamAbility::DiveVelocity(From, Land, DiveDuration, -Move->GetGravityZ());
}

void USLEvadeSlashAbility::LandAndStrike()
{
	if (bLanded) return;
	bLanded = true;
	GetWorld()->GetTimerManager().ClearTimer(LandTimer);

	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character) return;
	Character->GetCharacterMovement()->StopMovementImmediately();

	if (LandMontage)
	{
		UAbilityTask_PlayMontageAndWait* Task =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, LandMontage, 1.f);
		Task->OnInterrupted.AddDynamic(this, &USLEvadeSlashAbility::OnMontageEnded);
		Task->OnCancelled.AddDynamic(this, &USLEvadeSlashAbility::OnMontageEnded);
		Task->ReadyForActivation();
	}

	// Tek büyük vuruş: düşman iniş noktasının erişimindeyse
	AActor* Victim = EvadeTarget.Get();
	if (Victim && FVector::Dist2D(Victim->GetActorLocation(), Character->GetActorLocation()) <= StopDistance + StrikeReach)
	{
		ApplyDiveDamage(Victim);
		if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(Character))
		{
			Moments->PlayImpactFrame(Victim->GetActorLocation());
			Moments->PlayHeavyHitMoment(Character);
		}
	}

	GetWorld()->GetTimerManager().SetTimer(ControlTimer, this, &USLEvadeSlashAbility::ReturnControl,
		FMath::Max(ControlReturnDelay, KINDA_SMALL_NUMBER), false);
}

void USLEvadeSlashAbility::ApplyDiveDamage(AActor* Victim) const
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Victim);
	if (!Avatar || !TargetASC || TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Dead)) return;

	// Bloklanamaz (ödül vuruşu): hasar doğrudan, sonra saldırısı kesilir. Öldürmez: son vuruş kılıçla gelsin (fatal attack)
	const ASLCharacterBase* VictimChar = Cast<ASLCharacterBase>(Victim);
	const float Damage = VictimChar ? USLFinisherAbility::NonLethalDamage(DiveDamage, VictimChar->GetHealth()) : DiveDamage;
	if (!SLDamage::Apply(GetAbilitySystemComponentFromActorInfo(), TargetASC, DamageEffect, Damage, Avatar)) return;

	FGameplayCueParameters Cue;
	Cue.Location = Victim->GetActorLocation();
	Cue.Normal = (Avatar->GetActorLocation() - Victim->GetActorLocation()).GetSafeNormal();
	Cue.Instigator = Avatar;
	TargetASC->ExecuteGameplayCue(SLGameplayTags::GameplayCue_Hit, Cue);
	ASLSlashProjectile::InterruptVictim(Victim);
}

void USLEvadeSlashAbility::ReturnControl()
{
	if (IsActive()) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLEvadeSlashAbility::OnMontageEnded()
{
	// İniş animasyonu başka bir şeyle kesildi: kontrol hemen oyuncuda
	ReturnControl();
}

void USLEvadeSlashAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (const UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		Timers.ClearTimer(WaveTimer);
		Timers.ClearTimer(DiveTimer);
		Timers.ClearTimer(LandTimer);
		Timers.ClearTimer(ControlTimer);
	}
	LockMoveInput(false);
	EvadeTarget = nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void USLEvadeSlashAbility::LockMoveInput(bool bLock)
{
	// Controller kilitleri sayar: yalnızca kendi koyduğumuzu kaldır (giriş sahnesinin, bitiricinin kilidi kalsın)
	if (bLock == bMoveInputLocked) return;
	const APawn* Pawn = Cast<APawn>(GetAvatarActorFromActorInfo());
	AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (Controller) Controller->SetIgnoreMoveInput(bLock);
	bMoveInputLocked = bLock && Controller;
}

