// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/SLStateTreeTasks.h"

#include "AIController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FSLApproachTargetTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.AIController) return EStateTreeRunStatus::Failed;

	UpdateMovement(Data);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSLApproachTargetTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.AIController) return EStateTreeRunStatus::Failed;

	UpdateMovement(Data);
	return EStateTreeRunStatus::Running;
}

void FSLApproachTargetTask::ExitState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
}

void FSLApproachTargetTask::UpdateMovement(FInstanceDataType& Data)
{
	AAIController* Controller = Data.AIController;
	const APawn* Pawn = Controller->GetPawn();
	if (!Pawn || !Data.Target)
	{
		Controller->StopMovement();
		return;
	}

	const float Dist = FVector::Dist2D(Pawn->GetActorLocation(), Data.Target->GetActorLocation());

	if (const ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = Dist > Data.RunDistance ? Data.RunSpeed : Data.WalkSpeed;
	}

	const bool bMoving = Controller->GetMoveStatus() == EPathFollowingStatus::Moving;
	if (Dist <= Data.StopDistance)
	{
		if (bMoving) Controller->StopMovement();
		return;
	}

	// Durmuşken hedef azıcık kıpırdadı diye hemen yürüme: titremeyi önler
	if (!bMoving && Dist > Data.StopDistance + Data.RestartTolerance)
	{
		Controller->MoveToActor(Data.Target, Data.StopDistance, /*bStopOnOverlap*/ true,
			/*bUsePathfinding*/ true, /*bCanStrafe*/ true);
	}
}
