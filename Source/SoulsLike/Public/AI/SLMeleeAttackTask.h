// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Tasks/StateTreeAITask.h"
#include "SLMeleeAttackTask.generated.h"

class AAIController;
class ACharacter;

UENUM()
enum class ESLAttackPhase : uint8
{
	Approach,   // menzil dışında: saldırı menziline yürü
	Attacking,  // yetenek oynuyor
	Gap,        // seri: halkalar arası kısa bekleme, hedefe döner
	Opening     // seri bitti: savunmasız süre (State.Opening), yerinde durur
};

USTRUCT()
struct FSLMeleeAttackInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	// Bağla: AIController -> Target Actor
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> Target = nullptr;

	// Menzile bu kadar sürede varamazsa vazgeçer (sn)
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float ApproachTimeout = 2.5f;

	// Saldırıya giderken hız (cm/sn): koşu animasyonuyla uyumlu
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float ApproachSpeed = 450.f;

	// --- Çalışma anı durumu ---
	UPROPERTY()
	ESLAttackPhase Phase = ESLAttackPhase::Approach;

	UPROPERTY()
	int32 AttackIndex = INDEX_NONE;

	UPROPERTY()
	int32 ComboSteps = 1;

	UPROPERTY()
	float PhaseTime = 0.f;

	UPROPERTY()
	float SavedWalkSpeed = 0.f;

	// Seri (boss): MoveSet'teki indeks, oynayan halka, son halkanın teması
	UPROPERTY()
	int32 StringIndex = INDEX_NONE;

	UPROPERTY()
	int32 LinkIndex = 0;

	UPROPERTY()
	bool bLastLinkContact = false;

	// Halkanın iptal penceresi açılalı geçen süre (kapalıyken < 0)
	UPROPERTY()
	float CancelOpenFor = -1.f;
};

/**
 * Bir saldırı yapar: beyinden saldırı seçer, jeton alır, gerekirse menzile yürür,
 * yeteneği başlatır, komboyu kişiliğe göre sürdürür. Yetenek bitince Succeeded,
 * jeton alınamaz / menzile varılamaz / düşman sendelerse Failed. Çıkarken jetonu bırakır.
 */
USTRUCT(meta = (DisplayName = "SL Melee Attack", Category = "SoulsLike"))
struct SOULSLIKE_API FSLMeleeAttackTask : public FStateTreeAIActionTaskBase
{
	GENERATED_BODY()

	using FInstanceDataType = FSLMeleeAttackInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;

private:
	static EStateTreeRunStatus TickApproach(FInstanceDataType& Data, float Distance);
	static EStateTreeRunStatus TickAttacking(FInstanceDataType& Data);

	// Seri yolu (beyinde MoveSet varsa)
	static EStateTreeRunStatus EnterString(FInstanceDataType& Data, ACharacter* Character, float Distance);
	static EStateTreeRunStatus TickStringAttacking(FInstanceDataType& Data, float DeltaTime);
	static EStateTreeRunStatus TickStringGap(FInstanceDataType& Data, float DeltaTime);
	static EStateTreeRunStatus FinishLink(FInstanceDataType& Data);
};
