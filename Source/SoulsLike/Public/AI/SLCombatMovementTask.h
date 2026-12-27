// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Tasks/StateTreeAITask.h"
#include "SLCombatMovementTask.generated.h"

class AAIController;

// Düşmanın o anki hareket niyeti
UENUM()
enum class ESLCombatMoveMode : uint8
{
	Approach,   // uzakta: hedefe yaklaş
	Circle,     // mesafede: etrafında yan adımlarla dön
	Pause,      // dur ve kolla
	Retreat     // çok yakın: geri adım at
};

USTRUCT()
struct FSLCombatMovementInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	// Bağla: AIController -> Target Actor
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> Target = nullptr;

	// Hedefin etrafında dolaşılan mesafe (cm): kılıç menzilinin hemen dışı
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float DesiredDistance = 260.f;

	// Bu kadar sapma serbest; daha uzaksa yaklaşır (cm)
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float DistanceTolerance = 80.f;

	// Hedef bundan yakına gelirse geri adım atar (cm)
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float TooCloseDistance = 160.f;

	// Bundan uzaksa koşar (cm)
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float RunDistance = 700.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float RunSpeed = 450.f;

	// Yürüme animasyonlarının hızı (strafe blend space'iyle aynı olmalı)
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float WalkSpeed = 160.f;

	// Bir dönüş ya da bekleyişin süresi (sn, rastgele aralık)
	UPROPERTY(EditAnywhere, Category = "Parameter")
	FVector2D CircleDuration = FVector2D(1.2f, 2.8f);

	UPROPERTY(EditAnywhere, Category = "Parameter")
	FVector2D PauseDuration = FVector2D(0.6f, 1.6f);

	// Başka bir düşman saldırıyorsa (jeton onda) bu kadar daha uzakta bekler (cm)
	UPROPERTY(EditAnywhere, Category = "Parameter|Group", meta = (ClampMin = "0"))
	float WaitingExtraDistance = 180.f;

	// Beklerken saldıranla arasında hedefin etrafında en az bu açı olsun (derece): yana geçer
	UPROPERTY(EditAnywhere, Category = "Parameter|Group", meta = (ClampMin = "0", ClampMax = "180"))
	float FlankAngle = 90.f;

	// Mesafedeyken bekleme olasılığı (kalan: dönme)
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0", ClampMax = "1"))
	float PauseChance = 0.3f;

	// --- Çalışma anı durumu (düzenlenmez) ---
	UPROPERTY()
	ESLCombatMoveMode Mode = ESLCombatMoveMode::Approach;

	UPROPERTY()
	float ModeTimeLeft = 0.f;

	// +1 saat yönü, -1 tersi
	UPROPERTY()
	float CircleSign = 1.f;

	// Bu karede tutulan mesafe: DesiredDistance, başkası saldırırken + WaitingExtraDistance
	UPROPERTY()
	float ActiveDistance = 0.f;
};

/**
 * Savaş hareketi: uzaktaysa yaklaşır, mesafedeyken hedefin etrafında yan adımlarla döner,
 * ara sıra durup kollar, hedef fazla yaklaşırsa geri çekilir.
 * Beyin (USLEnemyBrainComponent) "saldırı zamanı" deyince Succeeded ile biter:
 * StateTree'de bunu saldırı durumuna geçiş olarak kullan. Beyin yoksa hiç bitmez.
 * Hata ayıklama: konsolda SL.AI.Debug 1 -> düşmanın üstünde mod ve mesafe yazar.
 */
USTRUCT(meta = (DisplayName = "SL Combat Movement", Category = "SoulsLike"))
struct SOULSLIKE_API FSLCombatMovementTask : public FStateTreeAIActionTaskBase
{
	GENERATED_BODY()

	using FInstanceDataType = FSLCombatMovementInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;

private:
	// Saldırı zamanı geldiyse true
	static bool Update(FInstanceDataType& Data, float DeltaTime);
	// bBoss: boss hiç durmaz (SLBossRules::ShouldPauseWhileWaiting)
	static void ChooseIdleMode(FInstanceDataType& Data, bool bBoss);
	static void MoveAround(FInstanceDataType& Data, const FVector& TargetLoc, const FVector& FromTarget);
	static void MoveAway(FInstanceDataType& Data, const FVector& TargetLoc, const FVector& FromTarget);
	static void FlankAwayFrom(FInstanceDataType& Data, const AActor* Attacker, const FVector& TargetLoc,
		const FVector& FromTarget);
	static void DrawDebug(const FInstanceDataType& Data, float Dist);
};
