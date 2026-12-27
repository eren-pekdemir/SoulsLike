// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/SLRetreatHopAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/SLAirSlamAbility.h"
#include "Animation/AnimInstance.h"
#include "Characters/SLCharacterBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLCombatFeelSettings.h"
#include "GameFramework/Character.h"
#include "Particles/ParticleSystem.h"
#include "SLGameplayTags.h"
#include "Combat/SLGhostTrailActor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

const FName USLRetreatHopAbility::DashRootMotionName(TEXT("SLRetreatDash"));

USLRetreatHopAbility::USLRetreatHopAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	// Sekerken beyin yeni saldırı başlatmasın
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Dodging);
}

void USLRetreatHopAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	if (!Character || !GetPlayedMontage() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Oyuncuya dönüp tam ters yöne, daha uzağa sıçrar
	const ASLCharacterBase* Self = Cast<ASLCharacterBase>(Character);
	HopTarget = Self ? Self->FindMeleeTarget(5000.f, 180.f) : nullptr;
	FaceTarget(0.f, /*bSnap*/ true);
	constexpr float FaceInterval = 0.02f;
	FTimerDelegate Face = FTimerDelegate::CreateUObject(this, &USLRetreatHopAbility::FaceTarget, FaceInterval, false);
	GetWorld()->GetTimerManager().SetTimer(FaceTimer, Face, FaceInterval, true);

	SLFeedbackFX::SpawnAt(Character, SLFeedbackFX::LoadKept(TakeoffEffect), SLMovement::FeetLocation(*Character),
		Character->GetActorRotation(), 1.f);

	if (Style == ESLRetreatStyle::Dash)
	{
		StartDash(Character);
		return;
	}

	UAbilityTask_PlayMontageAndWait* Task =
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, HopMontage, PlayRate);
	Task->OnCompleted.AddDynamic(this, &USLRetreatHopAbility::OnMontageFinished);
	Task->OnBlendOut.AddDynamic(this, &USLRetreatHopAbility::OnMontageFinished);
	Task->OnInterrupted.AddDynamic(this, &USLRetreatHopAbility::OnMontageFinished);
	Task->OnCancelled.AddDynamic(this, &USLRetreatHopAbility::OnMontageFinished);
	Task->ReadyForActivation();

	// Animasyonun kendi hareketi gövdeyi taşımaz; ayaklar yerden kesildiği an fiziksel sıçrayış başlar
	SetRootMotionIgnored(true);
	GetWorld()->GetTimerManager().SetTimer(TakeoffTimer, this, &USLRetreatHopAbility::Takeoff,
		FMath::Max(AnimTakeoffTime / PlayRate, KINDA_SMALL_NUMBER), false);
}

void USLRetreatHopAbility::StartDash(ACharacter* Character)
{
	// Oyuncunun shift'i gibi: yerde, sabit hızla, kök hareketi kaynağı taşır; montaj yalnızca görüntü
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	const AActor* Target = HopTarget.Get();
	const FVector From = Character->GetActorLocation();
	const FVector Land = HopLandingPoint(From, Target ? Target->GetActorLocation() : From, HopDistance,
		Character->GetActorForwardVector());
	const FVector Dir = (Land - From).GetSafeNormal2D();
	const float Duration = FMath::Max(DashDuration, 0.05f);

	SetRootMotionIgnored(true);
	UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, DashMontage, DashMontageRate, NAME_None, /*bStopWhenAbilityEnds*/ false);
	Task->ReadyForActivation();

	Move->ApplyRootMotionSource(SLMovement::MakeDash(DashRootMotionName, Dir, HopDistance, Duration));

	PlayTakeoffTrail(DashGhostCount);
	GetWorld()->GetTimerManager().SetTimer(LandTimer, this, &USLRetreatHopAbility::OnDashEnded, Duration, false);
}

void USLRetreatHopAbility::OnDashEnded()
{
	if (const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo())) Settle(*Character);
}

void USLRetreatHopAbility::Settle(const ACharacter& Character)
{
	SLFeedbackFX::SpawnAt(&Character, SLFeedbackFX::LoadKept(GetLandEffect()), SLMovement::FeetLocation(Character),
		Character.GetActorRotation(), 1.f);
	GetWorld()->GetTimerManager().SetTimer(RecoveryTimer, this, &USLRetreatHopAbility::FinishRecovery,
		FMath::Max(LandRecovery, KINDA_SMALL_NUMBER), false);
}

void USLRetreatHopAbility::PlayTakeoffTrail(int32 NumGhosts)
{
	PlayHopSound(TakeoffSound);
	GhostsLeft = NumGhosts;
	SpawnGhost();
	if (GhostsLeft > 0)
	{
		GetWorld()->GetTimerManager().SetTimer(GhostTimer, this, &USLRetreatHopAbility::SpawnGhost, GhostInterval, true);
	}
}

void USLRetreatHopAbility::Takeoff()
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Move) return;

	const FVector From = Character->GetActorLocation();
	const AActor* Target = HopTarget.Get();
	const FVector Land = HopLandingPoint(From, Target ? Target->GetActorLocation() : From, HopDistance,
		Character->GetActorForwardVector());
	Move->SetMovementMode(MOVE_Falling);
	// Ağır ama hızlı zıplama: uçuşta yerçekimi artar, kısa sürede de tepe yüksek kalır
	if (!bGravityBoosted)
	{
		SavedGravityScale = Move->GravityScale;
		Move->GravityScale = SavedGravityScale * HopGravityScale;
		bGravityBoosted = true;
	}
	Move->Velocity = USLAirSlamAbility::DiveVelocity(From, Land, HopAirTime, -Move->GetGravityZ());

	// Animasyonun havadaki kısmı uçuş boyunca sürer
	if (UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance())
	{
		Anim->Montage_SetPlayRate(HopMontage, FMath::Max(AnimLandTime - AnimTakeoffTime, 0.05f) / HopAirTime);
	}
	GetWorld()->GetTimerManager().SetTimer(LandTimer, this, &USLRetreatHopAbility::OnHopLanded, HopAirTime, false);

	PlayTakeoffTrail(GhostCount);
}

void USLRetreatHopAbility::RestoreGravity()
{
	if (!bGravityBoosted) return;
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr)
	{
		Move->GravityScale = SavedGravityScale;
	}
	bGravityBoosted = false;
}

void USLRetreatHopAbility::SpawnGhost()
{
	if (GhostsLeft <= 0)
	{
		GetWorld()->GetTimerManager().ClearTimer(GhostTimer);
		return;
	}
	--GhostsLeft;
	ASLGhostTrailActor::SpawnFrom(Cast<ACharacter>(GetAvatarActorFromActorInfo()));
}

void USLRetreatHopAbility::PlayHopSound(const TSoftObjectPtr<USoundBase>& Sound) const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (USoundBase* Loaded = Avatar ? SLFeedbackFX::LoadKept(Sound) : nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(Avatar, Loaded, Avatar->GetActorLocation());
	}
}

void USLRetreatHopAbility::FinishRecovery()
{
	// Animasyonun kalanını bekleme: harmanlayarak bırak, boss hemen sonraki hamleye geçsin
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (UAnimInstance* Anim = Character ? Character->GetMesh()->GetAnimInstance() : nullptr)
	{
		Anim->Montage_Stop(RecoveryBlendOut, GetPlayedMontage());
	}
	if (IsActive()) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLRetreatHopAbility::OnHopLanded()
{
	// Yere değdi: toparlanma normal hızda, ayak dibinde toz
	RestoreGravity();
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character) return;
	if (UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance())
	{
		Anim->Montage_SetPlayRate(HopMontage, PlayRate);
	}
	PlayHopSound(LandSound);
	Settle(*Character);
}

TSoftObjectPtr<UFXSystemAsset> USLRetreatHopAbility::GetLandEffect() const
{
	return LandEffect.IsNull() ? GetDefault<USLCombatFeelSettings>()->DashDustEffect : LandEffect;
}

void USLRetreatHopAbility::SetRootMotionIgnored(bool bIgnored)
{
	RootMotionMute.Set(Cast<ACharacter>(GetAvatarActorFromActorInfo()), bIgnored);
}

FVector USLRetreatHopAbility::HopLandingPoint(const FVector& From, const FVector& Target, float Distance, const FVector& Forward)
{
	FVector Away = From - Target;
	Away.Z = 0.f;
	if (!Away.Normalize())
	{
		Away = -FVector(Forward.X, Forward.Y, 0.f).GetSafeNormal();
	}
	return From + Away * Distance;
}

void USLRetreatHopAbility::FaceTarget(float DeltaTime, bool bSnap)
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	const AActor* Target = HopTarget.Get();
	if (!Avatar || !Target) return;
	const float Yaw = FacingYaw(Avatar->GetActorLocation(), Target->GetActorLocation(), Avatar->GetActorRotation().Yaw);
	const FRotator Desired(0.f, Yaw, 0.f);
	Avatar->SetActorRotation(bSnap ? Desired : FMath::RInterpTo(Avatar->GetActorRotation(), Desired, DeltaTime, HopTurnSpeed));
}

float USLRetreatHopAbility::FacingYaw(const FVector& From, const FVector& Target, float CurrentYaw)
{
	FVector To = Target - From;
	To.Z = 0.f;
	return To.IsNearlyZero() ? CurrentYaw : To.Rotation().Yaw;
}

void USLRetreatHopAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FaceTimer);
		World->GetTimerManager().ClearTimer(TakeoffTimer);
		World->GetTimerManager().ClearTimer(LandTimer);
		World->GetTimerManager().ClearTimer(GhostTimer);
		World->GetTimerManager().ClearTimer(RecoveryTimer);
	}
	// Atılma montajı yetenekten uzun sürebilir: kök hareketi geri açılmadan önce kes, boss kaymaya devam etmesin
	if (ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
	{
		UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
		if (Anim && DashMontage && Anim->Montage_IsPlaying(DashMontage)) Anim->Montage_Stop(0.2f, DashMontage);
	}
	SetRootMotionIgnored(false);
	RestoreGravity();
	if (bWasCancelled)
	{
		// Kesildiyse atılma kaynağı da dursun (vurulup sendelediyse kaymaya devam etmesin)
		if (const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
		{
			Character->GetCharacterMovement()->RemoveRootMotionSource(DashRootMotionName);
		}
	}
	// İndiği yerde yüzü oyuncuya dönük
	if (!bWasCancelled) FaceTarget(0.f, /*bSnap*/ true);
	HopTarget = nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void USLRetreatHopAbility::OnMontageFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
