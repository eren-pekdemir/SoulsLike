// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/SLCombatMovementTask.h"

#include "AIController.h"
#include "AI/SLAttackTokenSubsystem.h"
#include "AI/SLBossRules.h"
#include "AI/SLEnemyBrainComponent.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "StateTreeExecutionContext.h"

namespace
{
	TAutoConsoleVariable<int32> CVarAIDebug(
		TEXT("SL.AI.Debug"), 0,
		TEXT("Düşmanların savaş hareketi modunu ve hedefe mesafesini çiz (1 = açık)."));

	float RandomIn(const FVector2D& Range)
	{
		return FMath::FRandRange(FMath::Min(Range.X, Range.Y), FMath::Max(Range.X, Range.Y));
	}

	// Mesafe hatasının yön üzerindeki etkisi: 1 = hata DesiredDistance kadarsa 45°
	constexpr float RadialCorrectionGain = 1.f;
	constexpr float MaxRadialCorrection = 0.6f;
	// Önü bu kadar ileriye kadar NavMesh üzerinde açık olmalı (cm)
	constexpr float BlockCheckDistance = 120.f;

	// Hedef çevresinde dönüş yönü: teğet + mesafeyi koruyan içeri/dışarı bileşen
	FVector MoveDirection(const FVector& FromTarget, float CircleSign, float Dist, float DesiredDistance)
	{
		const FVector Tangent = FVector::CrossProduct(FVector::UpVector, FromTarget) * CircleSign;
		const float Error = DesiredDistance > 0.f ? (DesiredDistance - Dist) / DesiredDistance : 0.f;
		const float Radial = FMath::Clamp(Error * RadialCorrectionGain, -MaxRadialCorrection, MaxRadialCorrection);
		return (Tangent + FromTarget * Radial).GetSafeNormal2D();
	}

	// O yönde kısa bir NavMesh ışını: duvar/kenar varsa true
	bool IsBlocked(const ACharacter* Character, const FVector& Dir)
	{
		const FVector Start = Character->GetNavAgentLocation();
		FVector Hit;
		return UNavigationSystemV1::NavigationRaycast(const_cast<ACharacter*>(Character), Start,
			Start + Dir * BlockCheckDistance, Hit, nullptr, Character->GetController());
	}


	const TCHAR* ModeName(ESLCombatMoveMode Mode)
	{
		switch (Mode)
		{
		case ESLCombatMoveMode::Approach: return TEXT("Yaklas");
		case ESLCombatMoveMode::Circle:   return TEXT("Don");
		case ESLCombatMoveMode::Pause:    return TEXT("Bekle");
		case ESLCombatMoveMode::Retreat:  return TEXT("Geri cekil");
		}
		return TEXT("?");
	}
}

EStateTreeRunStatus FSLCombatMovementTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.AIController) return EStateTreeRunStatus::Failed;

	Data.Mode = ESLCombatMoveMode::Approach;
	Data.ModeTimeLeft = 0.f;
	Data.CircleSign = FMath::RandBool() ? 1.f : -1.f;
	Data.ActiveDistance = Data.DesiredDistance;

	// İlk karşılaşmada hemen saldırmasın, kısa bir süre kollasın
	if (USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController))
	{
		Brain->NotifyEngaged();
	}

	// Girişte saldırıya geçme: bir kare konumlansın (saldırı durumu hemen başarısız olursa döngü olmasın)
	Update(Data, 0.f);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSLCombatMovementTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.AIController) return EStateTreeRunStatus::Failed;

	return Update(Data, DeltaTime) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
}

void FSLCombatMovementTask::ExitState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
}

bool FSLCombatMovementTask::Update(FInstanceDataType& Data, float DeltaTime)
{
	AAIController* Controller = Data.AIController;
	ACharacter* Character = Cast<ACharacter>(Controller->GetPawn());
	if (!Character || !Data.Target)
	{
		Controller->StopMovement();
		return false;
	}

	// Sendeleme, yere düşme, vurulma, blok, kaçış: animasyon oynarken yürümesin (kayar)
	const USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Controller);
	if (Brain && (Brain->IsBusy() || Brain->IsReacting()))
	{
		Controller->StopMovement();
		DrawDebug(Data, FVector::Dist2D(Character->GetActorLocation(), Data.Target->GetActorLocation()));
		return false;
	}

	// Saldırı zamanı: konumlanma biter, StateTree saldırı durumuna geçer
	if (Brain && Brain->WantsToAttack(Data.Target))
	{
		return true;
	}

	// Deneme döngüsü: yerinde bekle, sıradaki seriyi aynı noktadan başlat
	if (Brain && Brain->IsTestLoopActive())
	{
		Controller->StopMovement();
		return false;
	}

	const FVector MyLoc = Character->GetActorLocation();
	const FVector TargetLoc = Data.Target->GetActorLocation();
	FVector FromTarget = MyLoc - TargetLoc;
	FromTarget.Z = 0.f;
	const float Dist = FromTarget.Size();
	FromTarget = Dist > KINDA_SMALL_NUMBER ? FromTarget / Dist : -Data.Target->GetActorForwardVector();

	// Grup: başka bir düşman saldırıyorsa biraz uzakta bekle ve onun yanından çekil.
	// Oyuncu iki yerden aynı anda sıkışmaz ama ikinci düşman görünür bir tehdit olarak kalır.
	const USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(Character);
	const AActor* Attacker = Tokens ? Tokens->FindOtherHolder(Character) : nullptr;
	Data.ActiveDistance = Data.DesiredDistance + (Attacker ? Data.WaitingExtraDistance : 0.f);
	// Sersemlikten toparlanıyor: saldırmadan önce uzakta bekler, yaklaşması saldırının habercisi olur
	const bool bKeepAway = Brain && Brain->IsKeepingDistance();
	if (bKeepAway) Data.ActiveDistance = FMath::Max(Data.ActiveDistance, Brain->GetRecoveryKeepDistance());

	// Mesafe kuralları zamanlayıcıdan önce gelir
	const bool bTooFar = Dist > Data.ActiveDistance + Data.DistanceTolerance;
	const bool bTooClose = Dist < (bKeepAway ? Data.ActiveDistance - Data.DistanceTolerance : Data.TooCloseDistance);

	if (bTooFar)
	{
		Data.Mode = ESLCombatMoveMode::Approach;
	}
	else if (bTooClose)
	{
		Data.Mode = ESLCombatMoveMode::Retreat;
	}
	else
	{
		// Yaklaşma ya da geri çekilme bittiyse, ya da süre dolduysa yeni bir niyet seç
		Data.ModeTimeLeft -= DeltaTime;
		const bool bWasRepositioning = Data.Mode == ESLCombatMoveMode::Approach || Data.Mode == ESLCombatMoveMode::Retreat;
		if (bWasRepositioning || Data.ModeTimeLeft <= 0.f)
		{
			ChooseIdleMode(Data, Brain && Brain->HasMoveSet());
		}
		if (Attacker)
		{
			FlankAwayFrom(Data, Attacker, TargetLoc, FromTarget);
		}
	}

	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	Move->MaxWalkSpeed = Dist > Data.RunDistance ? Data.RunSpeed : Data.WalkSpeed;

	const bool bMoving = Controller->GetMoveStatus() == EPathFollowingStatus::Moving;
	switch (Data.Mode)
	{
	case ESLCombatMoveMode::Approach:
		if (!bMoving)
		{
			Controller->MoveToActor(Data.Target, Data.ActiveDistance, /*bStopOnOverlap*/ true,
				/*bUsePathfinding*/ true, /*bCanStrafe*/ true);
		}
		break;

	case ESLCombatMoveMode::Circle:
		// Doğrudan girdi kullanılır: yol takibi açıksa onun hızı girdiyi ezer
		if (bMoving) Controller->StopMovement();
		MoveAround(Data, TargetLoc, FromTarget);
		break;

	case ESLCombatMoveMode::Pause:
		if (bMoving) Controller->StopMovement();
		break;

	case ESLCombatMoveMode::Retreat:
		if (bMoving) Controller->StopMovement();
		MoveAway(Data, TargetLoc, FromTarget);
		break;
	}

	DrawDebug(Data, Dist);
	return false;
}

void FSLCombatMovementTask::ChooseIdleMode(FInstanceDataType& Data, bool bBoss)
{
	// Boss beklerken dikilmez: hep dolaşır
	if (SLBossRules::ShouldPauseWhileWaiting(bBoss, Data.PauseChance, FMath::FRand()))
	{
		Data.Mode = ESLCombatMoveMode::Pause;
		Data.ModeTimeLeft = RandomIn(Data.PauseDuration);
		return;
	}

	// Yarı yarıya yön değiştir: hep aynı tarafa dönmesin
	if (Data.Mode == ESLCombatMoveMode::Circle || FMath::RandBool())
	{
		Data.CircleSign = -Data.CircleSign;
	}
	Data.Mode = ESLCombatMoveMode::Circle;
	Data.ModeTimeLeft = RandomIn(Data.CircleDuration);
}

void FSLCombatMovementTask::MoveAround(FInstanceDataType& Data, const FVector& TargetLoc, const FVector& FromTarget)
{
	ACharacter* Character = Cast<ACharacter>(Data.AIController->GetPawn());
	if (!Character) return;

	// Her karede doğrudan girdi: hedefe göre yan yön + mesafeyi koruyan küçük düzeltme.
	// (MoveTo ile nokta nokta gitmek her adımda frenleyip "tik tik" yürütüyordu.)
	const float Dist = FVector::Dist2D(Character->GetActorLocation(), TargetLoc);
	FVector Dir = MoveDirection(FromTarget, Data.CircleSign, Dist, Data.ActiveDistance);

	// Duvar ya da NavMesh kenarı: öbür yöne dön
	if (IsBlocked(Character, Dir))
	{
		Data.CircleSign = -Data.CircleSign;
		Dir = MoveDirection(FromTarget, Data.CircleSign, Dist, Data.ActiveDistance);
		if (IsBlocked(Character, Dir)) return;   // iki yan da kapalı: dur, bekle
	}
	Character->AddMovementInput(Dir, 1.f);
}

void FSLCombatMovementTask::FlankAwayFrom(FInstanceDataType& Data, const AActor* Attacker, const FVector& TargetLoc,
	const FVector& FromTarget)
{
	const FVector AttackerDir = (Attacker->GetActorLocation() - TargetLoc).GetSafeNormal2D();
	const float Separation = FMath::RadiansToDegrees(FMath::Acos(
		FMath::Clamp(FVector::DotProduct(FromTarget, AttackerDir), -1.f, 1.f)));
	if (Separation >= Data.FlankAngle) return;   // zaten yanda: serbest dolaş

	// Saldırana doğru değil, ondan uzaklaşan yöne dön; beklemek yerine yürü
	const FVector Tangent = FVector::CrossProduct(FVector::UpVector, FromTarget);
	Data.CircleSign = FVector::DotProduct(Tangent, AttackerDir) > 0.f ? -1.f : 1.f;
	if (Data.Mode == ESLCombatMoveMode::Pause)
	{
		Data.Mode = ESLCombatMoveMode::Circle;
		Data.ModeTimeLeft = RandomIn(Data.CircleDuration);
	}
}

void FSLCombatMovementTask::MoveAway(FInstanceDataType& Data, const FVector& TargetLoc, const FVector& FromTarget)
{
	ACharacter* Character = Cast<ACharacter>(Data.AIController->GetPawn());
	if (!Character) return;

	// Arkası kapalıysa geri çekilemez: yana kaç
	if (IsBlocked(Character, FromTarget))
	{
		Data.Mode = ESLCombatMoveMode::Circle;
		Data.ModeTimeLeft = RandomIn(Data.CircleDuration);
		return;
	}
	Character->AddMovementInput(FromTarget, 1.f);
}

void FSLCombatMovementTask::DrawDebug(const FInstanceDataType& Data, float Dist)
{
	if (CVarAIDebug.GetValueOnGameThread() <= 0) return;

	const APawn* Pawn = Data.AIController->GetPawn();
	if (!Pawn) return;

	// Beyin: bir sonraki saldırıya kalan süre ve jeton durumu
	FString BrainText = TEXT("beyin yok");
	if (const USLEnemyBrainComponent* Brain = USLEnemyBrainComponent::FindFor(Data.AIController))
	{
		const USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(Pawn);
		const bool bTokenFree = Tokens && Tokens->CanAcquire(Pawn);
		static const TCHAR* ReactionNames[] = { TEXT("-"), TEXT("fark etti"), TEXT("blok"), TEXT("kacis") };
		const int32 ReactionIndex = FMath::Clamp(static_cast<int32>(Brain->GetReaction()), 0, 3);
		BrainText = Brain->IsBusy()
			? FString(TEXT("mesgul (sendeleme/vurulma)"))
			: FString::Printf(TEXT("saldiri %.1fs  jeton %s  tepki %s"), Brain->GetSecondsUntilNextAttack(),
				bTokenFree ? TEXT("bos") : TEXT("dolu"), ReactionNames[ReactionIndex]);
	}
	const FString Text = FString::Printf(TEXT("%s  %.0f cm  %.1fs\n%s"),
		ModeName(Data.Mode), Dist, FMath::Max(Data.ModeTimeLeft, 0.f), *BrainText);
	DrawDebugString(Pawn->GetWorld(), FVector(0.f, 0.f, 110.f), Text, const_cast<APawn*>(Pawn), FColor::Yellow, 0.f, true);
	if (Data.Target)
	{
		DrawDebugCircle(Pawn->GetWorld(), Data.Target->GetActorLocation() - FVector(0, 0, 85.f), Data.ActiveDistance,
			48, FColor::Cyan, false, 0.f, 0, 1.5f, FVector(1, 0, 0), FVector(0, 1, 0), false);
	}
}
