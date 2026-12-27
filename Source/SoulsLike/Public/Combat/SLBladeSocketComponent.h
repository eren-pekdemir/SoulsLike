// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "SLBladeSocketComponent.generated.h"

/**
 * Görünmez yardımcı: kılıç ağzının iki ucunu soket olarak verir (BladeStart, BladeEnd).
 * Cascade "AnimTrail" izleri bağlı oldukları mesh'in iki soketinden çizilir; silah mesh'lerinde
 * bu soketler olmadığı için iz bu bileşene bağlanır, bu bileşen de silaha.
 */
UCLASS(ClassGroup = (SoulsLike))
class SOULSLIKE_API USLBladeSocketComponent : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	USLBladeSocketComponent();

	static const FName BladeStartSocket;
	static const FName BladeEndSocket;

	// Silahın yerel uzayında koruma ve uç noktaları
	void SetBladePoints(const FVector& InStart, const FVector& InEnd);

	virtual bool DoesSocketExist(FName InSocketName) const override;
	virtual FTransform GetSocketTransform(FName InSocketName,
		ERelativeTransformSpace TransformSpace = RTS_World) const override;

private:
	FVector BladeStart = FVector::ZeroVector;
	FVector BladeEnd = FVector::ZeroVector;
};
