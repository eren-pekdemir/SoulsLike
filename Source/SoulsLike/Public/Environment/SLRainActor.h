// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SLRainActor.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/**
 * Basit test yağmuru: oyuncunun kamerasının çevresindeki bir kutuda ince, yarı saydam çizgiler düşer.
 * Kutunun altına inen damla tepeye, kutunun dışında kalan damla öbür kenara sarılır;
 * böylece oyuncu nereye giderse gitsin hep yağmurun içinde kalır.
 */
UCLASS()
class SOULSLIKE_API ASLRainActor : public AActor
{
	GENERATED_BODY()

public:
	ASLRainActor();

	virtual void Tick(float DeltaTime) override;

	// Damlaları DeltaTime kadar düşürür ve Center çevresindeki kutuda tutar
	void StepRain(float DeltaTime, const FVector& Center);

	int32 GetDropCount() const { return Positions.Num(); }
	FVector GetDropLocation(int32 Index) const { return Positions.IsValidIndex(Index) ? Positions[Index] : FVector::ZeroVector; }

	UPROPERTY(EditAnywhere, Category = "Rain", meta = (ClampMin = "1", ClampMax = "20000"))
	int32 DropCount = 2500;

	// Kameranın çevresinde yağmurun yağdığı kutu: yatay yarıçap ve toplam yükseklik (cm)
	UPROPERTY(EditAnywhere, Category = "Rain", meta = (ClampMin = "100"))
	float Radius = 2000.f;

	UPROPERTY(EditAnywhere, Category = "Rain", meta = (ClampMin = "100"))
	float Height = 1800.f;

	UPROPERTY(EditAnywhere, Category = "Rain", meta = (ClampMin = "0"))
	float FallSpeed = 2400.f;

	// Rüzgâr: damlalar bu yöne kayar ve eğilir (cm/sn)
	UPROPERTY(EditAnywhere, Category = "Rain")
	FVector Wind = FVector(220.f, 90.f, 0.f);

	// Damla boyu: silindir 100 cm, yani 0.012 ≈ 1,2 cm kalınlık, 0.7 ≈ 70 cm çizgi
	UPROPERTY(EditAnywhere, Category = "Rain")
	FVector DropScale = FVector(0.012f, 0.012f, 0.7f);

	UPROPERTY(EditAnywhere, Category = "Rain")
	TObjectPtr<UStaticMesh> DropMesh;

	UPROPERTY(EditAnywhere, Category = "Rain")
	TObjectPtr<UMaterialInterface> DropMaterial;

protected:
	virtual void BeginPlay() override;

private:
	void SeedDrops(const FVector& Center);
	void PushInstances();

	UPROPERTY(VisibleAnywhere, Category = "Rain")
	TObjectPtr<UInstancedStaticMeshComponent> Drops;

	TArray<FVector> Positions;
	FRandomStream Stream{12345};
};
