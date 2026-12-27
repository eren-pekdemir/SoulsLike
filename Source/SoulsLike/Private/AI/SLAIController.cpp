// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/SLAIController.h"

#include "AI/SLAttackTokenSubsystem.h"
#include "AI/SLBossRules.h"
#include "AI/SLEnemyBrainComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "Components/StateTreeAIComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"
#include "TimerManager.h"

ASLAIController::ASLAIController()
{
	Perception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception"));
	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));

	// Takım sistemi yok: herkesi gör, oyuncu olmayanı aşağıda ele
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;

	ApplySightSettings();
	Perception->SetDominantSense(SightConfig->GetSenseImplementation());

	// Hangi StateTree çalışacağını düşman seçer (OnPossess'te verilir)
	StateTree = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTree"));
	StateTree->SetStartLogicAutomatically(false);
}

void ASLAIController::ApplySightSettings()
{
	SightConfig->SightRadius = SightRadius;
	SightConfig->LoseSightRadius = SightRadius * 1.2f;
	SightConfig->PeripheralVisionAngleDegrees = SightAngle * 0.5f;   // yarım açı ister
	SightConfig->SetMaxAge(LoseTargetTime);
	Perception->ConfigureSense(*SightConfig);
}

void ASLAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// Blueprint'te değiştirilen görüş ayarları constructor'dan sonra gelir: burada uygula
	ApplySightSettings();
	Perception->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &ASLAIController::OnTargetPerceptionUpdated);

	if (const ASLEnemyCharacter* Enemy = Cast<ASLEnemyCharacter>(InPawn))
	{
		if (UStateTree* Tree = Enemy->GetStateTree())
		{
			StateTree->SetStateTree(Tree);
			StateTree->StartLogic();
		}
	}

	// Skill galerisi: oyuncu gelene kadar kuklaya vurur
	if (AActor* Practice = GetPracticeTarget()) SetTarget(Practice);
}

void ASLAIController::OnUnPossess()
{
	StateTree->StopLogic(TEXT("Unpossessed"));
	SetTarget(nullptr);
	Super::OnUnPossess();
}

void ASLAIController::OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	// Şimdilik yalnızca oyuncuyu hedef alıyoruz
	const APawn* SensedPawn = Cast<APawn>(Actor);
	if (!SensedPawn || !SensedPawn->IsPlayerControlled()) return;

	if (Stimulus.WasSuccessfullySensed())
	{
		GetWorldTimerManager().ClearTimer(LoseTargetTimer);
		SetTarget(Actor);
	}
	else if (Actor == TargetActor)
	{
		// Gözden kayboldu: hemen bırakma, bir süre son görüldüğü yere doğru davranmaya devam etsin
		GetWorldTimerManager().SetTimer(LoseTargetTimer, this, &ASLAIController::ForgetTarget, LoseTargetTime, false);
	}
}

void ASLAIController::ForgetTarget()
{
	// Oyuncu gitti: skill galerisindeyse kuklaya döner
	SetTarget(SLBossRules::PickCombatTarget(nullptr, GetPracticeTarget()));
}

AActor* ASLAIController::GetPracticeTarget() const
{
	const APawn* ControlledPawn = GetPawn();
	const USLEnemyBrainComponent* Brain = ControlledPawn ? ControlledPawn->FindComponentByClass<USLEnemyBrainComponent>() : nullptr;
	return Brain ? Brain->GetPracticeTarget() : nullptr;
}

void ASLAIController::ClearTarget()
{
	GetWorldTimerManager().ClearTimer(LoseTargetTimer);
	SetTarget(nullptr);
}

void ASLAIController::HandlePawnDied()
{
	StateTree->StopLogic(TEXT("Died"));
	StopMovement();
	ClearTarget();
	Perception->SetSenseEnabled(UAISense_Sight::StaticClass(), false);

	if (USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(this))
	{
		Tokens->Release(GetPawn());
	}
}

void ASLAIController::SetTarget(AActor* NewTarget)
{
	if (TargetActor == NewTarget) return;
	TargetActor = NewTarget;

	if (NewTarget)
	{
		SetFocus(NewTarget);   // kontrol yönü hedefe döner, düşman ona bakar
	}
	else
	{
		ClearFocus(EAIFocusPriority::Gameplay);
	}

	if (ASLEnemyCharacter* Enemy = Cast<ASLEnemyCharacter>(GetPawn()))
	{
		Enemy->SetCombatFacing(NewTarget != nullptr);
		// Galeri: kuklaya vuran boss'un pelerini simüle edilmez, oyuncu gelince açılır
		Enemy->SetClothSimulated(ASLCharacterBase::SimulatesClothAgainst(NewTarget));
	}
}
