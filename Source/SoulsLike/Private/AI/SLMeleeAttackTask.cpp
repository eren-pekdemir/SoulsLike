// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/SLMeleeAttackTask.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AIController.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "AI/SLAttackTokenSubsystem.h"
#include "AI/SLEnemyBrainComponent.h"
#include "Characters/SLCharacterBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "StateTreeExecutionContext.h"

namespace
{
	// Saldırı noktasına MaxRange'in bu oranına kadar yaklaş: tam sınırda durup ıskalamasın
	constexpr float ApproachRangeRatio = 0.8f;

	USLEnemyBrainComponent* GetBrain(const AAIController* Controller)
	{
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		return Pawn ? Pawn->FindComponentByClass<USLEnemyBrainComponent>() : nullptr;
	}

	bool IsTargetAlive(const AActor* Target)
	{
		const ASLCharacterBase* Character = Cast<ASLCharacterBase>(Target);
		return Target && (!Character || !Character->IsDead());
	}
}

EStateTreeRunStatus FSLMeleeAttackTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.AttackIndex = INDEX_NONE;
	Data.Phase = ESLAttackPhase::Approach;
	Data.PhaseTime = 0.f;
	Data.SavedWalkSpeed = 0.f;

	ACharacter* Character = Data.AIController ? Cast<ACharacter>(Data.AIController->GetPawn()) : nullptr;
	USLEnemyBrainComponent* Brain = GetBrain(Data.AIController);
	if (!Character || !Brain || !IsTargetAlive(Data.Target) || Brain->IsBusy())
	{
		return EStateTreeRunStatus::Failed;
	}

	const float Distance = FVector::Dist2D(Character->GetActorLocation(), Data.Target->GetActorLocation());
	const int32 Index = Brain->ChooseAttack(Distance);
	if (Index == INDEX_NONE) return EStateTreeRunStatus::Failed;

	// Sıra bizde mi: başka bir düşman saldırıyorsa bekle
	USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(Character);
	if (Tokens && !Tokens->TryAcquire(Character)) return EStateTreeRunStatus::Failed;

	Data.AttackIndex = Index;
	Data.ComboSteps = Brain->RollComboSteps(Index);
	Brain->NotifyAttackStarted();
	Data.SavedWalkSpeed = Character->GetCharacterMovement()->MaxWalkSpeed;

	// Zaten menzildeyse aynı karede başlasın
	return TickApproach(Data, Distance);
}

EStateTreeRunStatus FSLMeleeAttackTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const APawn* Pawn = Data.AIController ? Data.AIController->GetPawn() : nullptr;
	const USLEnemyBrainComponent* Brain = GetBrain(Data.AIController);
	if (!Pawn || !Brain || !IsTargetAlive(Data.Target)) return EStateTreeRunStatus::Failed;

	// Sendeledi, yere düştü ya da vuruldu: saldırı bitti
	if (Brain->IsBusy()) return EStateTreeRunStatus::Failed;

	Data.PhaseTime += DeltaTime;
	if (Data.Phase == ESLAttackPhase::Approach)
	{
		const float Distance = FVector::Dist2D(Pawn->GetActorLocation(), Data.Target->GetActorLocation());
		return TickApproach(Data, Distance);
	}
	return TickAttacking(Data);
}

void FSLMeleeAttackTask::ExitState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.AIController) return;

	Data.AIController->StopMovement();

	ACharacter* Character = Cast<ACharacter>(Data.AIController->GetPawn());
	if (!Character) return;

	if (Data.SavedWalkSpeed > 0.f)
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = Data.SavedWalkSpeed;
	}

	if (USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(Character))
	{
		Tokens->Release(Character);
	}

	// Iskalasa ya da kesilse de bekleme başlar: aynı saldırıyı hemen tekrar denemesin
	if (Data.AttackIndex != INDEX_NONE)
	{
		if (USLEnemyBrainComponent* Brain = GetBrain(Data.AIController))
		{
			Brain->NotifyAttackFinished(Data.AttackIndex);
		}
	}
}

EStateTreeRunStatus FSLMeleeAttackTask::TickApproach(FInstanceDataType& Data, float Distance)
{
	ACharacter* Character = Cast<ACharacter>(Data.AIController->GetPawn());
	const USLEnemyBrainComponent* Brain = GetBrain(Data.AIController);
	const FSLEnemyAttack* Attack = Brain ? Brain->GetAttack(Data.AttackIndex) : nullptr;
	if (!Character || !Attack) return EStateTreeRunStatus::Failed;

	if (Distance <= Attack->MaxRange)
	{
		// Menzilde: dur ve vur. Hedefe dönme ve yapışma yeteneğin mıknatısında (Motion Warping).
		Data.AIController->StopMovement();
		Character->GetCharacterMovement()->MaxWalkSpeed = Data.SavedWalkSpeed;

		UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);
		if (!ASC || !ASC->TryActivateAbilityByClass(Attack->Ability))
		{
			return EStateTreeRunStatus::Failed;
		}
		Data.Phase = ESLAttackPhase::Attacking;
		Data.PhaseTime = 0.f;
		return EStateTreeRunStatus::Running;
	}

	if (Data.PhaseTime > Data.ApproachTimeout) return EStateTreeRunStatus::Failed;

	Character->GetCharacterMovement()->MaxWalkSpeed = Data.ApproachSpeed;
	if (Data.AIController->GetMoveStatus() != EPathFollowingStatus::Moving)
	{
		Data.AIController->MoveToActor(Data.Target, Attack->MaxRange * ApproachRangeRatio,
			/*bStopOnOverlap*/ true, /*bUsePathfinding*/ true, /*bCanStrafe*/ true);
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSLMeleeAttackTask::TickAttacking(FInstanceDataType& Data)
{
	APawn* Pawn = Data.AIController->GetPawn();
	const USLEnemyBrainComponent* Brain = GetBrain(Data.AIController);
	const FSLEnemyAttack* Attack = Brain ? Brain->GetAttack(Data.AttackIndex) : nullptr;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	if (!Attack || !ASC) return EStateTreeRunStatus::Failed;

	const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromClass(Attack->Ability);
	if (!Spec || !Spec->IsActive())
	{
		return EStateTreeRunStatus::Succeeded;   // saldırı bitti
	}

	// Kombo: istenen adıma gelene kadar "tıkla". Yetenek tıklamayı bir sonraki geçiş anında kullanır.
	const USLMeleeAttackAbility* Instance = Cast<USLMeleeAttackAbility>(Spec->GetPrimaryInstance());
	if (Instance && Instance->GetComboIndex() + 1 < Data.ComboSteps && Instance->GetComboInputTag().IsValid())
	{
		UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Pawn, Instance->GetComboInputTag(), FGameplayEventData());
	}
	return EStateTreeRunStatus::Running;
}
