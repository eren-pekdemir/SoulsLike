// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/SLAnimNotify_BladeEffect.h"

#include "Camera/CameraShakeBase.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"

void USLAnimNotify_BladeEffect::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (!MeshComp) return;

	AActor* Owner = MeshComp->GetOwner();
	const USLCombatComponent* Combat = Owner ? Owner->FindComponentByClass<USLCombatComponent>() : nullptr;

	FVector Location;
	FVector BladeDir;
	if (!Combat || !Combat->GetBladePoint(BladeAlpha, Location, BladeDir))
	{
		// Montaj önizlemesi gibi kılıcı olmayan durumlarda sağ elden çıkar
		Location = MeshComp->GetSocketLocation(TEXT("hand_r"));
		BladeDir = MeshComp->GetForwardVector();
	}

	const FRotator Rotation = (bSprayAlongBlade ? BladeDir : -BladeDir).Rotation();
	UWorld* World = MeshComp->GetWorld();

	if (Particle)
	{
		UGameplayStatics::SpawnEmitterAtLocation(World, Particle, Location, Rotation, Scale);
	}
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(World, Sound, Location);
	}

	ApplyImpact(Owner, Location);

	if (bImpactFrame && Cast<ASLCharacterBase>(Owner))   // montaj önizlemesinde değil
	{
		if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(Owner))
		{
			Moments->PlayImpactFrame(Location);
		}
	}
}

void USLAnimNotify_BladeEffect::ApplyImpact(AActor* Owner, const FVector& BladePoint) const
{
	ASLCharacterBase* Attacker = Cast<ASLCharacterBase>(Owner);
	if (!Attacker) return;   // montaj önizlemesi

	if (CameraShake)
	{
		if (APlayerController* PC = Cast<APlayerController>(Attacker->GetController()))
		{
			PC->ClientStartCameraShake(CameraShake, ShakeScale);
		}
	}

	if (HitStop <= 0.f) return;

	Attacker->ApplyHitStop(HitStop);

	// Kurban: kılıç ağzına en yakın, saldıran dışındaki karakter (bitiricide 2 m içinde tek kişi)
	ASLCharacterBase* Victim = nullptr;
	float BestDistSq = FMath::Square(250.f);
	for (TActorIterator<ASLCharacterBase> It(Attacker->GetWorld()); It; ++It)
	{
		if (*It == Attacker) continue;
		const float DistSq = FVector::DistSquared(It->GetActorLocation(), BladePoint);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Victim = *It;
		}
	}
	if (Victim)
	{
		Victim->ApplyHitStop(HitStop);
	}
}

FString USLAnimNotify_BladeEffect::GetNotifyName_Implementation() const
{
	return Particle ? FString::Printf(TEXT("Blade: %s"), *Particle->GetName()) : TEXT("Blade Effect");
}
