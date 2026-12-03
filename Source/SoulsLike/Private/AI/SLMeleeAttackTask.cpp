// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/SLMeleeAttackTask.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AIController.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "AI/SLAttackTokenSubsystem.h"
#include "AI/SLEnemyBrainComponent.h"
#include "AI/SLMoveSet.h"
#include "SLGameplayTags.h"
#include "Characters/SLCharacterBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "StateTreeExecutionContext.h"

namespace
{
	// Saldırı noktasına MaxRange'in bu oranına kadar yaklaş: tam sınırda durup ıskalamasın
	constexpr float ApproachRangeRatio = 0.8f;


	// Halkalar arası beklemede hedefe dönme hızı (oyuncunun saldırı yönlendirmesiyle aynı his)
	constexpr float StringGapTurnSpeed = 6.f;

	bool IsTargetAlive(const AActor* Target)
	{
		const ASLCharacterBase* Character = Cast<ASLCharacterBase>(Target);
		return Target && (!Character || !Character->IsDead());
	}

	// Şu anki saldırı: seri yolunda oynayan halka (menzil serinin), yoksa tek saldırı
	bool ResolveMeleeTaskAttack(const FSLMeleeAttackInstanceData& Data, const USLEnemyBrainComponent* Brain,
		TSubclassOf<USLMeleeAttackAbility>& OutAbility, float& OutRange)
	{
		if (!Brain) return false;
		if (const FSLAttackString* String = Brain->GetString(Data.StringIndex))
		{
			if (!String->Links.IsValidIndex(Data.LinkIndex)) return false;
			OutAbility = String->Links[Data.LinkIndex].Ability;
			OutRange = String->MaxRange;
			return OutAbility != nullptr;
		}
		const FSLEnemyAttack* Attack = Brain->GetAttack(Data.AttackIndex);
		if (!Attack) return false;
		OutAbility = Attack->Ability;
		OutRange = Attack->MaxRange;
		return OutAbility != nullptr;
	}

	const USLMeleeAttackAbility* FindMeleeTaskInstance(UAbilitySystemComponent* ASC,
		TSubclassOf<USLMeleeAttackAbility> Ability, bool& bOutActive)
	{
		const FGameplayAbilitySpec* Spec = ASC ? ASC->FindAbilitySpecFromClass(Ability) : nullptr;
		bOutActive = Spec && Spec->IsActive();
		return Spec ? Cast<USLMeleeAttackAbility>(Spec->GetPrimaryInstance()) : nullptr;
	}
}

EStateTreeRunStatus FSLMeleeAttackTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.AttackIndex = INDEX_NONE;
	Data.StringIndex = INDEX_NONE;
	Data.LinkIndex = 0;
	Data.bLastLinkContact = false;
	Data.Phase = ESLAttackPhase::Approach;
	Data.PhaseTime = 0.f;
	Data.SavedWalkSpeed = 0.f;

	ACharacter* Character = Data.AIController ? Cast<ACharacter>(Data.AIController->GetPawn()) : nullptr;
	USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController);
	if (!Character || !Brain || !IsTargetAlive(Data.Target) || Brain->IsBusy())
	{
		return EStateTreeRunStatus::Failed;
	}

	const float Distance = FVector::Dist2D(Character->GetActorLocation(), Data.Target->GetActorLocation());
	if (Brain->HasMoveSet()) return EnterString(Data, Character, Distance);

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
	const USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController);
	if (!Pawn || !Brain || !IsTargetAlive(Data.Target)) return EStateTreeRunStatus::Failed;

	// Sendeledi, yere düştü ya da vuruldu: saldırı bitti
	if (Brain->IsBusy()) return EStateTreeRunStatus::Failed;

	Data.PhaseTime += DeltaTime;
	switch (Data.Phase)
	{
	case ESLAttackPhase::Approach:
	{
		const float Distance = FVector::Dist2D(Pawn->GetActorLocation(), Data.Target->GetActorLocation());
		return TickApproach(Data, Distance);
	}
	case ESLAttackPhase::Gap:
		return TickStringGap(Data, DeltaTime);
	case ESLAttackPhase::Opening:
		return Brain->IsInOpening() ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
	default:
		return Data.StringIndex != INDEX_NONE ? TickStringAttacking(Data) : TickAttacking(Data);
	}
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
	USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController);
	if (Brain && Data.StringIndex != INDEX_NONE)
	{
		Brain->NotifyStringFinished(Data.StringIndex);
	}
	else if (Brain && Data.AttackIndex != INDEX_NONE)
	{
		Brain->NotifyAttackFinished(Data.AttackIndex);
	}
}

EStateTreeRunStatus FSLMeleeAttackTask::TickApproach(FInstanceDataType& Data, float Distance)
{
	ACharacter* Character = Cast<ACharacter>(Data.AIController->GetPawn());
	const USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController);
	TSubclassOf<USLMeleeAttackAbility> Ability;
	float MaxRange = 0.f;
	if (!Character || !ResolveMeleeTaskAttack(Data, Brain, Ability, MaxRange)) return EStateTreeRunStatus::Failed;

	if (Distance <= MaxRange)
	{
		// Menzilde: dur ve vur. Hedefe dönme ve yapışma yeteneğin mıknatısında (Motion Warping).
		Data.AIController->StopMovement();
		Character->GetCharacterMovement()->MaxWalkSpeed = Data.SavedWalkSpeed;

		UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);
		if (!ASC || !ASC->TryActivateAbilityByClass(Ability))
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
		Data.AIController->MoveToActor(Data.Target, MaxRange * ApproachRangeRatio,
			/*bStopOnOverlap*/ true, /*bUsePathfinding*/ true, /*bCanStrafe*/ true);
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSLMeleeAttackTask::TickAttacking(FInstanceDataType& Data)
{
	APawn* Pawn = Data.AIController->GetPawn();
	const USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController);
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

// ---------------------------------------------------------------------------
// Seri yolu (boss)
// ---------------------------------------------------------------------------

EStateTreeRunStatus FSLMeleeAttackTask::EnterString(FInstanceDataType& Data, ACharacter* Character, float Distance)
{
	USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController);
	const int32 Index = Brain ? Brain->ChooseString(Distance) : INDEX_NONE;
	const FSLAttackString* String = Brain ? Brain->GetString(Index) : nullptr;
	if (!String || String->Links.IsEmpty()) return EStateTreeRunStatus::Failed;

	USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(Character);
	if (Tokens && !Tokens->TryAcquire(Character)) return EStateTreeRunStatus::Failed;

	Data.StringIndex = Index;
	Data.LinkIndex = 0;
	Data.ComboSteps = String->Links[0].ComboSteps;
	Brain->NotifyStringStarted(Index);
	Data.SavedWalkSpeed = Character->GetCharacterMovement()->MaxWalkSpeed;
	return TickApproach(Data, Distance);
}

EStateTreeRunStatus FSLMeleeAttackTask::TickStringAttacking(FInstanceDataType& Data)
{
	APawn* Pawn = Data.AIController->GetPawn();
	const USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController);
	const FSLAttackString* String = Brain ? Brain->GetString(Data.StringIndex) : nullptr;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	if (!String || !ASC || !String->Links.IsValidIndex(Data.LinkIndex)) return EStateTreeRunStatus::Failed;

	const FSLStringLink& Link = String->Links[Data.LinkIndex];
	bool bActive = false;
	const USLMeleeAttackAbility* Instance = FindMeleeTaskInstance(ASC, Link.Ability, bActive);
	if (!bActive) return FinishLink(Data);

	// Kombo: istenen adıma gelene kadar "tıkla"
	const bool bStepsDone = !Instance || Instance->GetComboIndex() + 1 >= Data.ComboSteps;
	if (!bStepsDone && Instance->GetComboInputTag().IsValid())
	{
		UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Pawn, Instance->GetComboInputTag(), FGameplayEventData());
		return EStateTreeRunStatus::Running;
	}

	// Akıcı geçiş: sonraki halka beklemesizse iptal penceresinde hemen başlar
	const int32 Next = Data.LinkIndex + 1;
	if (bStepsDone && String->Links.IsValidIndex(Next) && String->Links[Next].Gap <= 0.f
		&& ASC->HasMatchingGameplayTag(SLGameplayTags::State_Window_Cancel))
	{
		Data.bLastLinkContact = Instance && Instance->HadContactThisActivation();
		if (ASC->TryActivateAbilityByClass(String->Links[Next].Ability))
		{
			Data.LinkIndex = Next;
			Data.ComboSteps = String->Links[Next].ComboSteps;
			Data.PhaseTime = 0.f;
		}
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSLMeleeAttackTask::FinishLink(FInstanceDataType& Data)
{
	APawn* Pawn = Data.AIController->GetPawn();
	USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController);
	const FSLAttackString* String = Brain ? Brain->GetString(Data.StringIndex) : nullptr;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	if (!String || !ASC) return EStateTreeRunStatus::Failed;

	bool bActive = false;
	const USLMeleeAttackAbility* Instance = FindMeleeTaskInstance(ASC, String->Links[Data.LinkIndex].Ability, bActive);
	Data.bLastLinkContact = Instance && Instance->HadContactThisActivation();

	// Sonraki halka: kısa beklemeden sonra (gerekirse yeniden yaklaşarak)
	if (String->Links.IsValidIndex(Data.LinkIndex + 1))
	{
		++Data.LinkIndex;
		Data.ComboSteps = String->Links[Data.LinkIndex].ComboSteps;
		Data.Phase = ESLAttackPhase::Gap;
		Data.PhaseTime = 0.f;
		return EStateTreeRunStatus::Running;
	}

	// Seri bitti: savunmasız süre. Jeton bırakılır, başka düşman sıra alabilir.
	Data.AIController->StopMovement();
	Brain->BeginOpening(Data.StringIndex, !Data.bLastLinkContact);
	if (USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(Pawn))
	{
		Tokens->Release(Pawn);
	}
	Data.Phase = ESLAttackPhase::Opening;
	Data.PhaseTime = 0.f;
	return Brain->IsInOpening() ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FSLMeleeAttackTask::TickStringGap(FInstanceDataType& Data, float DeltaTime)
{
	APawn* Pawn = Data.AIController->GetPawn();
	const USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController);
	const FSLAttackString* String = Brain ? Brain->GetString(Data.StringIndex) : nullptr;
	if (!Pawn || !String || !String->Links.IsValidIndex(Data.LinkIndex)) return EStateTreeRunStatus::Failed;

	// Hedefe dön: bir sonraki halka oyuncunun yeni yerine gelsin
	const FVector ToTarget = Data.Target->GetActorLocation() - Pawn->GetActorLocation();
	const FRotator Desired(0.f, ToTarget.Rotation().Yaw, 0.f);
	Pawn->SetActorRotation(FMath::RInterpTo(Pawn->GetActorRotation(), Desired, DeltaTime, StringGapTurnSpeed));

	if (Data.PhaseTime < String->Links[Data.LinkIndex].Gap) return EStateTreeRunStatus::Running;

	Data.Phase = ESLAttackPhase::Approach;
	Data.PhaseTime = 0.f;
	return TickApproach(Data, ToTarget.Size2D());
}
