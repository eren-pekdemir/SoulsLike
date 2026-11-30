// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Tasks/StateTreeAITask.h"
#include "SLStateTreeTasks.generated.h"

class AAIController;

USTRUCT()
struct FSLApproachTargetInstanceData
{
	GENERATED_BODY()

	// Şema bunu kendisi bağlar (StateTree AI Component)
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController = nullptr;

	// Bağla: AIController -> Target Actor
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> Target = nullptr;

	// Hedefin bu kadar yakınında durur (cm). Kılıç menzilinin biraz dışı.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float StopDistance = 250.f;

	// Bundan uzaktaysa koşar, yakındaysa savaş yürüyüşüyle yaklaşır (cm)
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float RunDistance = 700.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float RunSpeed = 450.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float WalkSpeed = 160.f;   // yürüme animasyonlarının gerçek hızı, ayak kaymasın

	// Durduktan sonra hedef bu kadar uzaklaşırsa yeniden yürür (titremeyi önler)
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0"))
	float RestartTolerance = 60.f;
};

/**
 * Hedefe yaklaşır ve StopDistance'ta durur; hedef uzaklaşırsa yeniden yaklaşır.
 * Hiç bitmez (Running): savaş durumunda sürekli çalışan "mesafe tut" görevi.
 */
USTRUCT(meta = (DisplayName = "SL Approach Target", Category = "SoulsLike"))
struct SOULSLIKE_API FSLApproachTargetTask : public FStateTreeAIActionTaskBase
{
	GENERATED_BODY()

	using FInstanceDataType = FSLApproachTargetInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;

private:
	static void UpdateMovement(FInstanceDataType& Data);
};
