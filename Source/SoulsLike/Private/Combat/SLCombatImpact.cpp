// Çarpma efektleri: kıvılcım, et vuruşu parlaması, kan ve yerdeki leke.
// SLCombatComponent sınıfının parçası; çekirdek SLCombatComponent.cpp'de.

#include "Combat/SLCombatComponent.h"

#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLHitPolish.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"

void USLCombatComponent::PlayHitImpact(const FHitResult& Hit, bool bHeavy) const
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const TSoftObjectPtr<UFXSystemAsset> Effect = SLFeedbackFX::ResolveImpact(GetEffectTheme(), Settings);
	if (Effect.IsNull()) return;

	const float Scale = Settings->HitImpactScale * (bHeavy ? Settings->HeavyImpactScale : 1.f);
	const FVector Location = SLFeedbackFX::ImpactLocation(Hit);
	// Efekt kılıcın savrulduğu yönde yatsın (kameraya ucundan bakıp kaybolmasın)
	const FRotator Rotation = SLFeedbackFX::ImpactRotation(Hit.TraceEnd - Hit.TraceStart, Hit.ImpactNormal);
	SLFeedbackFX::SpawnAt(this, SLFeedbackFX::LoadKept(Effect), Location, Rotation, Scale);
}

void USLCombatComponent::PlayHitFlash(const FLinearColor& Color)
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	UMaterialInterface* OverlayBase = SLFeedbackFX::LoadKept(Settings->TelegraphOverlayMaterial);
	if (!Body || !OverlayBase) return;

	StopTelegraphFlash();   // aynı overlay yuvası: vuruş ipucu parlamasını keser
	OverlayMaterial = UMaterialInstanceDynamic::Create(OverlayBase, this);
	OverlayMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	OverlayMaterial->SetScalarParameterValue(TEXT("Alpha"), 1.f);
	PreviousOverlay = Body->GetOverlayMaterial();
	Body->SetOverlayMaterial(OverlayMaterial);
	HitFlashStartTime = GetWorld()->GetTimeSeconds();
}

void USLCombatComponent::UpdateHitFlash()
{
	const float Duration = GetDefault<USLCombatFeelSettings>()->HitFlashTime;
	const float Elapsed = GetWorld()->GetTimeSeconds() - HitFlashStartTime;
	if (Elapsed >= Duration || !OverlayMaterial)
	{
		HitFlashStartTime = -1.f;
		StopTelegraphFlash();
		return;
	}
	OverlayMaterial->SetScalarParameterValue(TEXT("Alpha"), SLHitPolish::HitFlashAlpha(Elapsed, Duration));
}

void USLCombatComponent::PlayFleshImpact(const FHitResult& Hit)
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const ACharacter* Victim = Cast<ACharacter>(GetOwner());
	const FVector Impact = SLFeedbackFX::ImpactLocation(Hit);

	// Kılıç izi kapsüle değer: kan kapsülün değil gövdenin yüzeyinden, en yakın kemiğin üstünden çıksın
	USkeletalMeshComponent* Mesh = Victim ? Victim->GetMesh() : nullptr;
	FVector BoneLocation = Impact;
	FName Bone = Mesh ? Mesh->FindClosestBone(Impact, &BoneLocation, 0.f, /*bRequirePhysicsAsset*/ true) : NAME_None;
	if (Mesh && Bone.IsNone()) Bone = Mesh->FindClosestBone(Impact, &BoneLocation);
	const FVector Location = Bone.IsNone() ? Impact : SLFeedbackFX::BloodAnchor(Impact, BoneLocation, Settings->BloodBodyRadius);
	FVector Outward = Location - BoneLocation;
	if (Outward.IsNearlyZero()) Outward = FVector(Hit.ImpactNormal);
	const FVector Dir = SLFeedbackFX::BloodDirection(FVector(Hit.TraceEnd - Hit.TraceStart), Outward, Settings->BloodAlongCut);

	// Düşman kanı daha büyük: orada çarpma kıvılcımı yok (SLHitPolish::PlaysImpactSparks)
	const float Scale = Settings->BloodScale * (Victim && Victim->IsPlayerControlled() ? 1.f : Settings->EnemyBloodScale);
	UFXSystemComponent* Blood = SLFeedbackFX::SpawnAt(this, SLFeedbackFX::LoadKept(Settings->BloodEffect), Location, Dir.Rotation(), Scale);
	// Yaraya bağlı: boss sendelerken kan gövdeden kopmasın
	if (Blood && Mesh && !Bone.IsNone()) Blood->AttachToComponent(Mesh, FAttachmentTransformRules::KeepWorldTransform, Bone);
	SpawnBloodDecal(Location);

	if (USoundBase* Flesh = SLFeedbackFX::LoadNoRepeat(Settings->HitFleshSounds, LastFleshIndex))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Flesh, Location);
	}
}

void USLCombatComponent::SpawnBloodDecal(const FVector& From) const
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	UMaterialInterface* Material = SLFeedbackFX::LoadKept(Settings->BloodDecalMaterial);
	UWorld* World = GetWorld();
	if (!Material || !World) return;

	// Damla biraz yana savrulur; altındaki zemini bul
	constexpr float DropScatter = 35.f;
	const FVector Start = From + FVector(FMath::FRandRange(-DropScatter, DropScatter), FMath::FRandRange(-DropScatter, DropScatter), 0.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BloodDecal), false, GetOwner());
	FHitResult Ground;
	if (!World->LineTraceSingleByObjectType(Ground, Start, Start - FVector(0.f, 0.f, Settings->BloodDecalTraceDepth),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params)) return;

	const float Size = FMath::FRandRange(Settings->BloodDecalSize.X, Settings->BloodDecalSize.Y);
	constexpr float DecalDepth = 20.f;
	const FRotator Down(-90.f, FMath::FRandRange(0.f, 360.f), 0.f);   // decal X ekseninden yansıtır: aşağı
	const float Lifetime = Settings->BloodDecalLifetime;
	if (UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(World, Material, FVector(DecalDepth, Size, Size),
		Ground.ImpactPoint, Down, Lifetime))
	{
		Decal->SetFadeScreenSize(0.f);
		Decal->SetFadeOut(Lifetime * 0.7f, Lifetime * 0.3f, false);
	}
}
