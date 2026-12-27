// Fill out your copyright notice in the Description page of Project Settings.

#include "Environment/SLRainActor.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace SLRainActorHelpers
{
	// Value'yu [Center - Half, Center + Half] aralığına sarar (bir kenardan çıkan öbüründen girer)
	float WrapAround(float Value, float Center, float Half)
	{
		const float Span = Half * 2.f;
		const float Local = FMath::Fmod(Value - (Center - Half), Span);
		return Center - Half + (Local < 0.f ? Local + Span : Local);
	}
}

ASLRainActor::ASLRainActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Drops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Drops"));
	Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drops->SetCastShadow(false);
	Drops->SetMobility(EComponentMobility::Movable);
	// Damlalar dünya konumunda tutulur; kutu kameranın çevresinde olduğu için sınırları hiç kırpılmasın
	Drops->SetAbsolute(true, true, true);
	Drops->bNeverDistanceCull = true;
	Drops->SetBoundsScale(100.f);
	RootComponent = Drops;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded()) DropMesh = Cylinder.Object;
}

void ASLRainActor::BeginPlay()
{
	Super::BeginPlay();
	Drops->SetStaticMesh(DropMesh);
	if (DropMaterial) Drops->SetMaterial(0, DropMaterial);
}

void ASLRainActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	StepRain(DeltaTime, Camera ? Camera->GetCameraLocation() : GetActorLocation());
	PushInstances();
}

void ASLRainActor::StepRain(float DeltaTime, const FVector& Center)
{
	if (Positions.Num() != DropCount) SeedDrops(Center);

	const FVector Velocity = Wind + FVector(0.f, 0.f, -FallSpeed);
	const float HalfHeight = Height * 0.5f;
	for (FVector& P : Positions)
	{
		P += Velocity * DeltaTime;
		P.X = SLRainActorHelpers::WrapAround(P.X, Center.X, Radius);
		P.Y = SLRainActorHelpers::WrapAround(P.Y, Center.Y, Radius);
		P.Z = SLRainActorHelpers::WrapAround(P.Z, Center.Z, HalfHeight);
	}
}

void ASLRainActor::SeedDrops(const FVector& Center)
{
	Positions.SetNum(FMath::Max(DropCount, 0));
	for (FVector& P : Positions)
	{
		P = Center + FVector(Stream.FRandRange(-Radius, Radius), Stream.FRandRange(-Radius, Radius),
			Stream.FRandRange(-Height * 0.5f, Height * 0.5f));
	}
}

void ASLRainActor::PushInstances()
{
	// Çizgiler düşüş yönüne eğik durur (rüzgârda yan yağar)
	const FVector Velocity = Wind + FVector(0.f, 0.f, -FallSpeed);
	const FQuat Tilt = FQuat::FindBetweenNormals(FVector::DownVector, Velocity.GetSafeNormal());

	TArray<FTransform> Transforms;
	Transforms.Reserve(Positions.Num());
	for (const FVector& P : Positions) Transforms.Emplace(Tilt, P, DropScale);

	if (Drops->GetInstanceCount() != Transforms.Num())
	{
		Drops->ClearInstances();
		Drops->AddInstances(Transforms, false, /*bWorldSpace*/ true);
	}
	else
	{
		Drops->BatchUpdateInstancesTransforms(0, Transforms, /*bWorldSpace*/ true, /*bMarkRenderStateDirty*/ true);
	}
}
