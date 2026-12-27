// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLDashAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Characters/SLCharacterBase.h"
#include "Characters/SLMovementHelpers.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLGhostTrailActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimInstance.h"
#include "Curves/CurveFloat.h"
#include "Components/SkeletalMeshComponent.h"
#include "Particles/ParticleSystem.h"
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

	// Adım mı takla mı: adımın hemen ardından basıldıysa takla
	CurrentMove = PeekNextMove(GetWorld()->GetTimeSeconds(), Feel->RollChainWindow);
	const bool bRoll = CurrentMove == ESLDodgeMove::Roll;

	// Yön: girdi yoksa geri
	FVector Input = Character->GetDodgeInput();
	Input.Z = 0.f;
	const bool bHasInput = Input.Normalize();
	const FVector Dir = bHasInput ? Input : -Character->GetActorForwardVector().GetSafeNormal2D();
	const float Distance = bRoll ? Feel->RollDistance : (bHasInput ? Feel->DashDistance : Feel->BackstepDistance);
	const float Duration = FMath::Max(bRoll ? Feel->RollDuration : Feel->DashDuration, 0.05f);

	// Kilitsizken gittiği yöne döner; kilitliyken adımda hedefe bakar (yan/geri atılma), takla ise
	// gittiği yöne ileri yuvarlanır ve bitene kadar hedefe dönmez
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	if (bHasInput && SLDodgeRules::FacesMoveDirection(Character->IsStrafing(), bRoll))
	{
		Character->SetActorRotation(Dir.Rotation());
		if (Move->bUseControllerDesiredRotation)
		{
			Move->bUseControllerDesiredRotation = false;
			bRestoreControllerRotation = true;
		}
	}

	// Bitince durup kalmasın, hafif süzülsün
	const TSharedRef<FRootMotionSource_ConstantForce> Force =
		SLMovement::MakeDash(RootMotionName, Dir, Distance, Duration, /*EndVelocity*/ Dir * 150.f);
	if (bRoll)
	{
		// Takla başta hızlı, sonda yavaş: birden durup ayağa fırlamasın (ortalama güç 1, mesafe aynı)
		if (!RollStrengthCurve)
		{
			RollStrengthCurve = NewObject<UCurveFloat>(this);
			for (const FVector2f& Key : SLDodgeRules::RollStrengthKeys())
			{
				const FKeyHandle KeyHandle = RollStrengthCurve->FloatCurve.AddKey(Key.X, Key.Y);
				RollStrengthCurve->FloatCurve.SetKeyInterpMode(KeyHandle, RCIM_Linear);
			}
		}
		Force->StrengthOverTime = RollStrengthCurve;
	}
	Move->ApplyRootMotionSource(Force);

	// Görüntü: yönlü adım ya da takla montajı (InPlace); eksik dizi ya da boş yuva sadece görüntüsüz kalır
	const TArray<TObjectPtr<UAnimMontage>>& Montages = bRoll ? RollMontages : DirectionalMontages;
	PlayedMontage.Reset();
	if (Montages.Num() == 8)
	{
		int32 Index = 4;
		if (bHasInput)
		{
			const float Angle = FMath::FindDeltaAngleDegrees(Character->GetActorRotation().Yaw, Dir.Rotation().Yaw);
			Index = (FMath::RoundToInt(Angle / 45.f) + 8) % 8;
		}
		if (UAnimMontage* Montage = Montages[Index])
		{
			// Takla: yuvarlanan kısım hareket süresine sığar, ayağa kalkış hareket bitince oynar
			const float Rate = bRoll
				? SLDodgeRules::RollMontageRate(Montage->GetPlayLength(), Duration, Feel->RollAnimTravelFraction)
				: Feel->DashMontageRate;
			PlayedMontage = Montage;
			UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
				this, NAME_None, Montage, Rate, NAME_None, /*bStopWhenAbilityEnds*/ false);
			Task->ReadyForActivation();
		}
	}

	// Dokunulmazlık
	ASC->AddLooseGameplayTag(SLGameplayTags::State_Invulnerable);
	bInvulnerable = true;
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.SetTimer(InvulnerableTimer, FTimerDelegate::CreateUObject(this, &USLDashAbility::EndInvulnerability),
		FMath::Max(bRoll ? Feel->RollInvulnerableTime : Feel->DashInvulnerableTime, 0.01f), false);

	SpawnDust(Character);

	// Hayalet izi (ayardan; varsayılan yok)
	GhostsLeft = Feel->GhostCount;
	if (GhostsLeft > 0) SpawnGhost();
	if (GhostsLeft > 0)
	{
		Timers.SetTimer(GhostTimer, FTimerDelegate::CreateUObject(this, &USLDashAbility::SpawnGhost),
			FMath::Max(Feel->GhostInterval, 0.01f), true);
	}

	Timers.SetTimer(FinishTimer, FTimerDelegate::CreateUObject(this, &USLDashAbility::FinishDash),
		Duration + Feel->DashRecovery, false);
}

ESLDodgeMove USLDashAbility::PeekNextMove(float Now, float ChainWindow) const
{
	return SLDodgeRules::ChooseMove(LastMove, LastMoveEndTime, Now, ChainWindow);
}

void USLDashAbility::RecordMoveEnd(ESLDodgeMove Move, float EndTime)
{
	LastMove = Move;
	LastMoveEndTime = EndTime;
}

void USLDashAbility::ResetChain()
{
	LastMove = ESLDodgeMove::Step;
	LastMoveEndTime = -100.f;
}

void USLDashAbility::SpawnDust(const ACharacter* Character) const
{
	UFXSystemAsset* Effect = SLFeedbackFX::LoadKept(GetDefault<USLCombatFeelSettings>()->DashDustEffect);
	if (!Effect || !Character) return;

	SLFeedbackFX::SpawnAt(this, Effect, SLMovement::FeetLocation(*Character), Character->GetActorRotation(), 1.f);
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

	// Kilitli takla bitti: yine hedefe dönsün
	if (bRestoreControllerRotation)
	{
		if (const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
		{
			Character->GetCharacterMovement()->bUseControllerDesiredRotation = true;
		}
		bRestoreControllerRotation = false;
	}

	// Kesildiyse (kusursuz kaçış) adım/takla görüntüsü de dursun
	if (bWasCancelled && PlayedMontage.IsValid())
	{
		const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
		if (UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
		{
			Anim->Montage_Stop(0.1f, PlayedMontage.Get());
		}
	}
	PlayedMontage.Reset();

	// Zincir: bitti ya da kesildi, fark etmez; sıradaki basış buna göre adım ya da takla
	if (const UWorld* World = GetWorld())
	{
		RecordMoveEnd(CurrentMove, World->GetTimeSeconds());
	}
	USLGameplayAbility::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
