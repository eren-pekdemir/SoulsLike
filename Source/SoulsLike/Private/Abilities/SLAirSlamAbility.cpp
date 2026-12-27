// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/SLAirSlamAbility.h"
#include "AbilitySystemComponent.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Camera/CameraShakeBase.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLFeedbackFX.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "SLGameplayTags.h"
#include "Sound/SoundBase.h"
#include "Animation/AnimInstance.h"
#include "Characters/SLCharacterBase.h"
#include "AnimNotifyState_MotionWarping.h"
#include "TimerManager.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

namespace AirSlamDive
{
	// Montajdaki ilk Motion Warping penceresi (başlangıç, süre; sn). Yoksa null
	const FAnimNotifyEvent* FindAirSlamDiveWindow(const UAnimMontage* Montage)
	{
		if (!Montage) return nullptr;
		for (const FAnimNotifyEvent& Notify : Montage->Notifies)
		{
			if (Cast<UAnimNotifyState_MotionWarping>(Notify.NotifyStateClass)) return &Notify;
		}
		return nullptr;
	}
}

USLAirSlamAbility::USLAirSlamAbility()
{
	// Oyuncu nerede olursa olsun dalış onun üstüne iner (dizinin menzili 1500)
	MagnetRange = 5000.f;
}

void USLAirSlamAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	// Mıknatıs hedefi adım başında (Super içinde) kurulur: yer seviyesini ondan önce al
	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	GroundZ = Avatar ? Avatar->GetActorLocation().Z : 0.f;
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (!IsActive()) return;

	// Kök hareketin dikey kısmı (yükseliş, dalış) ancak uçuş kipinde uygulanır
	if (ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
	{
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	}
	SetSwordGlow(true);
	SetPassThroughPawns(true);
	SetCrushing(true);

	GetWorld()->GetTimerManager().SetTimer(TelegraphTimer, this, &USLAirSlamAbility::PlayApexTelegraph,
		FMath::Max(TelegraphTime / FMath::Max(EffectivePlayRate(), 0.1f), KINDA_SMALL_NUMBER), false);

	const FAnimNotifyEvent* Window = AirSlamDive::FindAirSlamDiveWindow(Steps.IsEmpty() ? nullptr : Steps[0].Montage.Get());
	if (Window && Window->GetTriggerTime() > 0.f)
	{
		const float Rate = FMath::Max(EffectivePlayRate(), 0.1f);
		DiveDuration = DiveTime(Window->GetDuration(), Rate, DiveSpeedUp);
		GetWorld()->GetTimerManager().SetTimer(DiveTimer, this, &USLAirSlamAbility::BeginDive,
			Window->GetTriggerTime() / Rate, false);
	}

	UAbilityTask_WaitGameplayEvent* LandTask =
		UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, SLGameplayTags::Event_AirSlam_Land);
	LandTask->EventReceived.AddDynamic(this, &USLAirSlamAbility::OnLanded);
	LandTask->ReadyForActivation();
}

void USLAirSlamAbility::OnLanded(FGameplayEventData Payload)
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character) return;
	GetWorld()->GetTimerManager().ClearTimer(DiveSteerTimer);
	SetPassThroughPawns(false);
	SetRootMotionPaused(false);
	SetDiveAnimSpeedUp(false);
	ClearWeaponGlow();

	const FVector Feet = SLMovement::FeetLocation(*Character);
	SLFeedbackFX::SpawnAt(Character, SLFeedbackFX::LoadKept(LandingEffect), Feet, Character->GetActorRotation(), 1.f);
	// Kılıcın yere vurduğu yerde patlama
	const FVector BlastPoint = Feet + Character->GetActorForwardVector() * LandingBlastForward;
	SLFeedbackFX::SpawnAt(Character, SLFeedbackFX::LoadKept(LandingBlast), BlastPoint, Character->GetActorRotation(), LandingBlastScale);
	if (LandingSound) UGameplayStatics::PlaySoundAtLocation(Character, LandingSound, Feet);
	if (LandingShake)
	{
		// PlayWorldCameraShake ölçek almaz: yerel oyunculara uzaklıkla sönen LandingShakeScale ile oynat
		constexpr float ShakeRadius = 2500.f;
		for (FConstPlayerControllerIterator It = Character->GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager) continue;
			const float Dist = FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), Feet);
			const float Scale = LandingShakeScale * (1.f - FMath::Clamp(Dist / ShakeRadius, 0.f, 1.f));
			if (Scale > KINDA_SMALL_NUMBER) PC->ClientStartCameraShake(LandingShake, Scale);
		}
	}
}

FVector USLAirSlamAbility::DiveVelocity(const FVector& From, const FVector& Land, float Time, float Gravity)
{
	const float T = FMath::Max(Time, KINDA_SMALL_NUMBER);
	FVector Velocity = (Land - From) / T;                    // yatay: sabit hız
	Velocity.Z = (Land.Z - From.Z) / T + 0.5f * Gravity * T;  // dikey: yer çekimiyle tam T'de iner
	return Velocity;
}

FVector USLAirSlamAbility::DiveSteerVelocity(const FVector& Current, const FVector& Land, float Remaining, float Gravity,
	float Cutoff, const FVector& CurrentVelocity)
{
	if (Remaining <= Cutoff) return CurrentVelocity;
	return DiveVelocity(Current, Land, Remaining, Gravity);
}

float USLAirSlamAbility::DiveTime(float WindowDuration, float PlayRate, float SpeedUp)
{
	return WindowDuration / (FMath::Max(PlayRate, 0.1f) * FMath::Max(SpeedUp, 1.f));
}

FVector USLAirSlamAbility::DiveLandingPoint(const FVector& From, const FVector& Target, float StopDistance, float GroundZ)
{
	FVector ToTarget = Target - From;
	ToTarget.Z = 0.f;
	const float Dist = ToTarget.Size();
	const FVector Point = Dist > StopDistance ? Target - ToTarget / Dist * StopDistance : From;
	return FVector(Point.X, Point.Y, GroundZ);
}

void USLAirSlamAbility::PlayApexTelegraph()
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	USLCombatComponent* Combat = Avatar ? Avatar->FindComponentByClass<USLCombatComponent>() : nullptr;
	if (IsActive() && Combat) Combat->PlayTelegraph(GetEffectiveColor(), /*bFirstStep*/ true, AttackType == ESLAttackType::Heavy);
}

void USLAirSlamAbility::BeginDive()
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	if (!IsActive() || !Move || Move->MovementMode != MOVE_Flying) return;
	Move->SetMovementMode(MOVE_Falling);

	if (DiveDuration <= 0.f) return;

	// Hedef yoksa (oyuncu öldü) olduğu yere iner
	const ASLCharacterBase* Boss = Cast<ASLCharacterBase>(Character);
	const AActor* Target = Boss ? Boss->FindMeleeTarget(MagnetRange, MagnetMaxAngle) : nullptr;
	const FVector From = Character->GetActorLocation();
	const float StopDistance = Steps.IsEmpty() ? 110.f : Steps[0].WarpStopDistance;
	const FVector Land = DiveLandingPoint(From, Target ? Target->GetActorLocation() : From, StopDistance, GroundZ);

	if (Target)
	{
		FVector ToTarget = Target->GetActorLocation() - From;
		ToTarget.Z = 0.f;
		if (!ToTarget.IsNearlyZero()) Character->SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
	}

	SetRootMotionPaused(true);
	SetDiveAnimSpeedUp(true);
	Move->Velocity = DiveVelocity(From, Land, DiveDuration, -Move->GetGravityZ());

	// İnerken oyuncu kaçarsa dalış onun yeni yerine kıvrılır (son DiveHomingCutoff saniye hariç)
	DiveEndTime = GetWorld()->GetTimeSeconds() + DiveDuration;
	if (Target) GetWorld()->GetTimerManager().SetTimer(DiveSteerTimer, this, &USLAirSlamAbility::SteerDive, 1.f / 60.f, true);
}

void USLAirSlamAbility::SteerDive()
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	const ASLCharacterBase* Boss = Cast<ASLCharacterBase>(Character);
	const AActor* Target = Boss ? Boss->FindMeleeTarget(MagnetRange, MagnetMaxAngle) : nullptr;
	const float Remaining = DiveEndTime - GetWorld()->GetTimeSeconds();
	if (!IsActive() || !Move || !Target || Move->MovementMode != MOVE_Falling || Remaining <= DiveHomingCutoff)
	{
		GetWorld()->GetTimerManager().ClearTimer(DiveSteerTimer);
		return;
	}
	const FVector From = Character->GetActorLocation();
	const float StopDistance = Steps.IsEmpty() ? 110.f : Steps[0].WarpStopDistance;
	const FVector Land = DiveLandingPoint(From, Target->GetActorLocation(), StopDistance, GroundZ);
	Move->Velocity = DiveSteerVelocity(From, Land, Remaining, -Move->GetGravityZ(), DiveHomingCutoff, Move->Velocity);
	FVector ToTarget = Target->GetActorLocation() - From;
	ToTarget.Z = 0.f;
	if (!ToTarget.IsNearlyZero()) Character->SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
}

void USLAirSlamAbility::SetRootMotionPaused(bool bPaused)
{
	RootMotionMute.Set(Cast<ACharacter>(GetAvatarActorFromActorInfo()), bPaused);
}

void USLAirSlamAbility::SetDiveAnimSpeedUp(bool bFast)
{
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UAnimInstance* Anim = Character ? Character->GetMesh()->GetAnimInstance() : nullptr;
	UAnimMontage* Montage = Steps.IsEmpty() ? nullptr : Steps[0].Montage.Get();
	if (!Anim || !Montage || bFast == bDiveAnimFast) return;
	// Dalış kısa sürer: iniş pozu ve iniş bildirimi yere değişle aynı anda gelsin
	const float Rate = FMath::Max(EffectivePlayRate(), 0.1f) * (bFast ? FMath::Max(DiveSpeedUp, 1.f) : 1.f);
	Anim->Montage_SetPlayRate(Montage, Rate);
	bDiveAnimFast = bFast;
}

void USLAirSlamAbility::SetSwordGlow(bool bOn) const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (USLCombatComponent* Combat = Avatar ? Avatar->FindComponentByClass<USLCombatComponent>() : nullptr)
	{
		Combat->SetSustainedTrail(bOn);
	}
}

void USLAirSlamAbility::ClearWeaponGlow() const
{
	// Uçan kılıçlardan kalan kırmızı kılıç yere değince eski haline döner
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (USLCombatComponent* Combat = Avatar ? Avatar->FindComponentByClass<USLCombatComponent>() : nullptr)
	{
		Combat->ClearWeaponGlow();
	}
}

void USLAirSlamAbility::SetCrushing(bool bCrushing)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC || bCrushing == bCrushingTagAdded) return;
	if (bCrushing) ASC->AddLooseGameplayTag(SLGameplayTags::State_Attack_Crushing);
	else ASC->RemoveLooseGameplayTag(SLGameplayTags::State_Attack_Crushing);
	bCrushingTagAdded = bCrushing;
}

void USLAirSlamAbility::SetPassThroughPawns(bool bPassThrough)
{
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	if (!Capsule || bPassThrough == bPassingThroughPawns) return;

	if (bPassThrough)
	{
		SavedPawnResponse = Capsule->GetCollisionResponseToChannel(ECC_Pawn);
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	}
	else
	{
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, SavedPawnResponse);
	}
	bPassingThroughPawns = bPassThrough;
}

void USLAirSlamAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DiveTimer);
		World->GetTimerManager().ClearTimer(DiveSteerTimer);
		World->GetTimerManager().ClearTimer(TelegraphTimer);
	}
	// Nasıl biterse bitsin (iniş, parry, sendeleme, ölüm) havada kalmasın
	if (ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
	{
		UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		if (Move && Move->MovementMode == MOVE_Flying) Move->SetMovementMode(MOVE_Walking);
	}
	SetSwordGlow(false);
	ClearWeaponGlow();
	SetCrushing(false);
	SetPassThroughPawns(false);
	SetRootMotionPaused(false);
	SetDiveAnimSpeedUp(false);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
