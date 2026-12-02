// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SLGhostTrailActor.generated.h"

class ACharacter;
class UPoseableMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Hayalet kopya: karakterin o anki pozunu (gövde, kafa ve diğer iskelet parçaları) donmuş, saydam bir
 * kopya olarak bırakır; kısa sürede solar ve kendini siler. Atılma ve arkaya geçişte kullanılır.
 * Materyal ve süre: Project Settings -> SoulsLike Combat Feel -> Dash (Ghost Material, "Opacity" parametresi).
 */
UCLASS()
class SOULSLIKE_API ASLGhostTrailActor : public AActor
{
	GENERATED_BODY()

public:
	ASLGhostTrailActor();

	static ASLGhostTrailActor* SpawnFrom(ACharacter* Source);

	virtual void Tick(float DeltaSeconds) override;

private:
	void CopyFrom(ACharacter* Source);
	static void HideClothBones(UPoseableMeshComponent* Part);

	UPROPERTY() TArray<TObjectPtr<UPoseableMeshComponent>> Parts;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	float Age = 0.f;
	float Lifetime = 0.3f;
	float StartOpacity = 0.5f;
};
