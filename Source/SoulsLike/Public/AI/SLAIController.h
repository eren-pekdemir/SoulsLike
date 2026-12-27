// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "SLAIController.generated.h"

class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class UStateTreeAIComponent;

/**
 * Düşmanların beyni: görme algısıyla oyuncuyu bulur, onu hedef olarak tutar,
 * davranışı düşman Blueprint'inde seçilen StateTree'ye bırakır.
 * StateTree hedefi TargetActor'dan okur (bağlama: AIController -> Target Actor).
 */
UCLASS()
class SOULSLIKE_API ASLAIController : public AAIController
{
	GENERATED_BODY()

public:
	ASLAIController();

	UFUNCTION(BlueprintPure, Category = "AI")
	AActor* GetTargetActor() const { return TargetActor; }

	UFUNCTION(BlueprintPure, Category = "AI")
	bool HasTarget() const { return TargetActor != nullptr; }

	// Hedef öldü ya da artık ilgilenilmiyor: savaştan çık (StateTree Idle'a döner)
	void ClearTarget();

	// Düşman öldü: StateTree durur, odak ve hareket bırakılır, saldırı jetonu geri verilir
	void HandlePawnDied();

	// StateTree'nin okuduğu hedef (oyuncu). Görülmeyince LoseTargetTime sonra silinir.
	// StateTree bağlamalarında görünsün diye public: değiştirmek için SetTarget kullanılır.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "AI")
	TObjectPtr<AActor> TargetActor;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	// Bölmedeki boss'un kuklası (beynin PracticeTarget'ı), yoksa boş
	AActor* GetPracticeTarget() const;

	UPROPERTY(VisibleAnywhere, Category = "AI")
	TObjectPtr<UAIPerceptionComponent> Perception;

	UPROPERTY(VisibleAnywhere, Category = "AI")
	TObjectPtr<UStateTreeAIComponent> StateTree;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	// Görüş mesafesi (cm) ve açısı (derece, toplam)
	UPROPERTY(EditDefaultsOnly, Category = "AI|Perception")
	float SightRadius = 1500.f;

	UPROPERTY(EditDefaultsOnly, Category = "AI|Perception")
	float SightAngle = 140.f;

	// Oyuncu gözden kaybolduktan bu kadar saniye sonra hedef bırakılır
	UPROPERTY(EditDefaultsOnly, Category = "AI|Perception")
	float LoseTargetTime = 5.f;

private:
	UFUNCTION()
	void OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

	void ApplySightSettings();
	void SetTarget(AActor* NewTarget);
	void ForgetTarget();

	FTimerHandle LoseTargetTimer;
};
