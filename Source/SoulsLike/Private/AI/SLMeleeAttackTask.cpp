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
#include "AI/SLBossRules.h"
#include "SLGameplayTags.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "StateTreeExecutionContext.h"
#include "SoulsLike.h"

namespace
{

	// Vuruşlar bitince iptal penceresi bu kadar açık kalır (vuruş okunsun), sonra halka biter: toparlanma
	// kuyruğu beklenmez, sonraki halka / seri ya da geri sekme hemen başlar
	constexpr float EarlyLinkEndHold = 0.2f;

	// Halkalar arası beklemede hedefe dönme hızı (oyuncunun saldırı yönlendirmesiyle aynı his)
	constexpr float StringGapTurnSpeed = 6.f;

	// Sonraki kombo adımı hedefe yetişir mi (adımın mıknatıs menzili, AI menziliyle aynı pay)
	bool IsComboTargetInReach(const APawn* Pawn, const AActor* Target, const USLMeleeAttackAbility* Instance)
	{
		if (!Pawn || !Target || !Instance) return false;
		const float Distance = FVector::Dist2D(Pawn->GetActorLocation(), Target->GetActorLocation());
		return SLBossRules::ShouldContinueCombo(Distance, Instance->GetMagnetRange() * 1.2f);
	}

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

	// Halkanın rengini yeteneğe ver (ezmiyorsa önceki dizinin rengini temizler)
	void ApplyMeleeLinkColor(UAbilitySystemComponent* ASC, const FSLStringLink& Link)
	{
		const FGameplayAbilitySpec* Spec = ASC && Link.Ability ? ASC->FindAbilitySpecFromClass(Link.Ability) : nullptr;
		USLMeleeAttackAbility* Instance = Spec ? Cast<USLMeleeAttackAbility>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Instance) return;
		Instance->SetColorOverride(SLBossRules::ResolveLinkColor(Link.bOverrideColor, Link.Color, Instance->AttackColor));
	}
}

EStateTreeRunStatus FSLMeleeAttackTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.AttackIndex = INDEX_NONE;
	Data.StringIndex = INDEX_NONE;
	Data.LinkIndex = 0;
	Data.CancelOpenFor = -1.f;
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
		return Data.StringIndex != INDEX_NONE ? TickStringAttacking(Data, DeltaTime) : TickAttacking(Data);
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

	if (SLBossRules::CanStartLink(Distance, MaxRange))
	{
		// Menzilde (deneme döngüsünde de): dur ve vur. Hedefe dönme ve yapışma yeteneğin mıknatısında (Motion Warping).
		Data.AIController->StopMovement();
		Character->GetCharacterMovement()->MaxWalkSpeed = Data.SavedWalkSpeed;

		UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);
		const FSLAttackString* String = Brain ? Brain->GetString(Data.StringIndex) : nullptr;
		if (String && String->Links.IsValidIndex(Data.LinkIndex))
		{
			ApplyMeleeLinkColor(ASC, String->Links[Data.LinkIndex]);
		}
		if (!ASC || !ASC->TryActivateAbilityByClass(Ability))
		{
			return EStateTreeRunStatus::Failed;
		}
		if (USLCombatComponent::IsTraceDebugOn())
		{
			UE_LOG(LogSoulsLike, Display, TEXT("[Trace] %s starts %s at (%.0f, %.0f), %.0f from %s (range %.0f)"),
				*GetNameSafe(Character), *GetNameSafe(Ability.Get()), Character->GetActorLocation().X,
				Character->GetActorLocation().Y, Distance, *GetNameSafe(Data.Target), MaxRange);
		}
		Data.Phase = ESLAttackPhase::Attacking;
		Data.PhaseTime = 0.f;
		return EStateTreeRunStatus::Running;
	}

	if (Data.PhaseTime > Data.ApproachTimeout) return EStateTreeRunStatus::Failed;

	Character->GetCharacterMovement()->MaxWalkSpeed = Data.ApproachSpeed;
	if (Data.AIController->GetMoveStatus() != EPathFollowingStatus::Moving)
	{
		float AgentRadius = 0.f, GoalRadius = 0.f, HalfHeight = 0.f;
		Character->GetSimpleCollisionCylinder(AgentRadius, HalfHeight);
		Data.Target->GetSimpleCollisionCylinder(GoalRadius, HalfHeight);
		Data.AIController->MoveToActor(Data.Target, SLBossRules::ApproachAcceptance(MaxRange, AgentRadius, GoalRadius),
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
	// Oyuncu uzaklaştıysa havayı kesmez: kalan adımlar bırakılır
	const USLMeleeAttackAbility* Instance = Cast<USLMeleeAttackAbility>(Spec->GetPrimaryInstance());
	if (Instance && Instance->GetComboIndex() + 1 < Data.ComboSteps && !IsComboTargetInReach(Pawn, Data.Target, Instance))
	{
		Data.ComboSteps = Instance->GetComboIndex() + 1;
	}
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

	// Deneme döngüsü (skill galerisi) jeton beklemez: bölmeler aynı anda oynar
	USLAttackTokenSubsystem* Tokens = Brain->UsesAttackTokens() ? USLAttackTokenSubsystem::Get(Character) : nullptr;
	if (Tokens && !Tokens->TryAcquire(Character)) return EStateTreeRunStatus::Failed;

	Data.StringIndex = Index;
	Data.LinkIndex = 0;
	Data.ComboSteps = String->Links[0].ComboSteps;
	Brain->NotifyStringStarted(Index);
	Data.SavedWalkSpeed = Character->GetCharacterMovement()->MaxWalkSpeed;
	if (!Brain->IsTestLoopActive()) return TickApproach(Data, Distance);

	// Deneme döngüsü boss'u başlangıç yerine ışınlar: menzil oradan yeniden ölçülür (yoksa eski
	// mesafeyle "menzildeyim" sanıp uzaktan vurur ve ıskalar)
	Brain->ResetToTestAnchor(Data.Target);
	return TickApproach(Data, FVector::Dist2D(Character->GetActorLocation(), Data.Target->GetActorLocation()));
}

EStateTreeRunStatus FSLMeleeAttackTask::TickStringAttacking(FInstanceDataType& Data, float DeltaTime)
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

	// Kombo: istenen adıma gelene kadar "tıkla". Vuruş ıskalasa da aynı kombo sürer (adım başında
	// oyuncuya döner); oyuncu erişimden çıktıysa kalan adımlar bırakılır, boss yaklaşıp sonraki halkaya geçer.
	const bool bInReach = IsComboTargetInReach(Pawn, Data.Target, Instance);
	if (Instance && !bInReach && Instance->GetComboIndex() + 1 < Data.ComboSteps)
	{
		Data.ComboSteps = Instance->GetComboIndex() + 1;
	}
	const bool bStepsDone = !Instance || Instance->GetComboIndex() + 1 >= Data.ComboSteps;
	if (!bStepsDone && Instance->GetComboInputTag().IsValid())
	{
		UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Pawn, Instance->GetComboInputTag(), FGameplayEventData());
		return EStateTreeRunStatus::Running;
	}

	// Akıcı geçiş: sonraki halka beklemesizse iptal penceresinde hemen başlar
	const int32 Next = Data.LinkIndex + 1;
	// Oyuncu uzaktaysa beklemeli yoldan (dön, yaklaş) gider
	if (bStepsDone && bInReach && String->Links.IsValidIndex(Next) && String->Links[Next].Gap <= 0.f
		&& ASC->HasMatchingGameplayTag(SLGameplayTags::State_Window_Cancel))
	{
		Data.bLastLinkContact = Instance && Instance->HadContactThisActivation();
		ApplyMeleeLinkColor(ASC, String->Links[Next]);
		if (ASC->TryActivateAbilityByClass(String->Links[Next].Ability))
		{
			Data.LinkIndex = Next;
			Data.ComboSteps = String->Links[Next].ComboSteps;
			Data.PhaseTime = 0.f;
			Data.CancelOpenFor = -1.f;
			return EStateTreeRunStatus::Running;
		}
	}

	// Anında zincir olmadı (son halka, beklemeli halka ya da oyuncu uzakta): toparlanmayı kes, devam et
	const bool bCancelOpen = ASC->HasMatchingGameplayTag(SLGameplayTags::State_Window_Cancel);
	Data.CancelOpenFor = bCancelOpen ? FMath::Max(Data.CancelOpenFor, 0.f) + DeltaTime : -1.f;
	const USLCombatComponent* Combat = Pawn ? Pawn->FindComponentByClass<USLCombatComponent>() : nullptr;
	const bool bTracing = Combat && Combat->IsTracing();
	if (SLBossRules::ShouldEndLinkEarly(bStepsDone, bCancelOpen, bTracing, Data.CancelOpenFor, EarlyLinkEndHold))
	{
		if (const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromClass(Link.Ability))
		{
			ASC->CancelAbilityHandle(Spec->Handle);
		}
		Data.CancelOpenFor = -1.f;
		return FinishLink(Data);
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSLMeleeAttackTask::FinishLink(FInstanceDataType& Data)
{
	APawn* Pawn = Data.AIController->GetPawn();
	USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController);
	const FSLAttackString* String = Brain ? Brain->GetString(Data.StringIndex) : nullptr;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	if (!String || !ASC || !String->Links.IsValidIndex(Data.LinkIndex)) return EStateTreeRunStatus::Failed;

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

	// Seri bitti. Jeton bırakılır, başka düşman sıra alabilir.
	Data.AIController->StopMovement();
	if (USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(Pawn))
	{
		Tokens->Release(Pawn);
	}

	// Ya havalanarak geri seker (açılış yok) ya da savunmasız kalır
	if (SLBossRules::ShouldRetreat(String->RetreatChance, FMath::FRand())
		&& Brain->TryRetreat())
	{
		return EStateTreeRunStatus::Succeeded;
	}
	Brain->BeginOpening(Data.StringIndex, !Data.bLastLinkContact);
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
