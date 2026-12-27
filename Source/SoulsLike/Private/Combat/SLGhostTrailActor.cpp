// Fill out your copyright notice in the Description page of Project Settings.


#include "Combat/SLGhostTrailActor.h"

#include "Combat/SLFeedbackFX.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName GhostOpacityParam(TEXT("Opacity"));
}

ASLGhostTrailActor::ASLGhostTrailActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ASLGhostTrailActor* ASLGhostTrailActor::SpawnFrom(ACharacter* Source)
{
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	if (!Source || Feel->GhostMaterial.IsNull()) return nullptr;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASLGhostTrailActor* Ghost = Source->GetWorld()->SpawnActor<ASLGhostTrailActor>(
		ASLGhostTrailActor::StaticClass(), Source->GetActorTransform(), Params);
	if (Ghost)
	{
		Ghost->Lifetime = FMath::Max(Feel->GhostLifetime, 0.05f);
		Ghost->StartOpacity = Feel->GhostOpacity;
		Ghost->CopyFrom(Source);
	}
	return Ghost;
}

void ASLGhostTrailActor::CopyFrom(ACharacter* Source)
{
	UMaterialInterface* Material = SLFeedbackFX::LoadKept(GetDefault<USLCombatFeelSettings>()->GhostMaterial);
	if (!Material) return;

	TArray<USkeletalMeshComponent*> Meshes;
	Source->GetComponents<USkeletalMeshComponent>(Meshes);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		if (!Mesh || !Mesh->GetSkeletalMeshAsset() || !Mesh->IsVisible()) continue;

		UPoseableMeshComponent* Part = NewObject<UPoseableMeshComponent>(this);
		Part->SetupAttachment(GetRootComponent());
		Part->RegisterComponent();
		Part->SetSkinnedAssetAndUpdate(Mesh->GetSkeletalMeshAsset());
		Part->SetWorldTransform(Mesh->GetComponentTransform());
		Part->CopyPoseFromSkeletalComponent(Mesh);
		HideClothBones(Part);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);

		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Material, this);
		MID->SetScalarParameterValue(GhostOpacityParam, StartOpacity);
		for (int32 i = 0; i < Part->GetNumMaterials(); ++i)
		{
			Part->SetMaterial(i, MID);
		}
		Parts.Add(Part);
		Materials.Add(MID);
	}
}

void ASLGhostTrailActor::HideClothBones(UPoseableMeshComponent* Part)
{
	const TArray<FString>& Prefixes = GetDefault<USLCombatFeelSettings>()->GhostHiddenBonePrefixes;
	if (Prefixes.IsEmpty()) return;

	for (int32 i = 0; i < Part->GetNumBones(); ++i)
	{
		const FName Bone = Part->GetBoneName(i);
		const FString Name = Bone.ToString();
		for (const FString& Prefix : Prefixes)
		{
			if (Name.StartsWith(Prefix, ESearchCase::IgnoreCase))
			{
				Part->HideBoneByName(Bone, EPhysBodyOp::PBO_None);
				break;
			}
		}
	}
}

void ASLGhostTrailActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	const float Alpha = FMath::Clamp(1.f - Age / Lifetime, 0.f, 1.f);
	for (UMaterialInstanceDynamic* MID : Materials)
	{
		MID->SetScalarParameterValue(GhostOpacityParam, StartOpacity * Alpha * Alpha);
	}
	if (Age >= Lifetime)
	{
		Destroy();
	}
}
