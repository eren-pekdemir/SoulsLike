// Fill out your copyright notice in the Description page of Project Settings.

#include "Combat/SLSlashProjectile.h"
#include "Abilities/SLFinisherAbility.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLDamage.h"
#include "Combat/SLFeedbackFX.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Characters/SLCharacterBase.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "SLGameplayTags.h"

ASLSlashProjectile::ASLSlashProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(60.f);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetGenerateOverlapEvents(true);
	RootComponent = Collision;

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bAutoActivate = false;
	Movement->InitialSpeed = 0.f;
	Movement->Velocity = FVector::ZeroVector;

	Visual = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(
		TEXT("/Game/Hack_And_Slash_FX/VFX_Niagara/Slashes/NS_Lightning_Slash.NS_Lightning_Slash")));
	ImpactEffect = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(
		TEXT("/Game/Hack_And_Slash_FX/VFX_Niagara/Impacts/NS_Lightning_Slash_Impact.NS_Lightning_Slash_Impact")));
}

ASLSlashProjectile* ASLSlashProjectile::FireFromBlade(ASLCharacterBase* Shooter, AActor* Victim,
	TSubclassOf<ASLSlashProjectile> Class, float InDamage, TSubclassOf<UGameplayEffect> InEffect)
{
	UWorld* World = Shooter ? Shooter->GetWorld() : nullptr;
	if (!World || !Victim) return nullptr;

	FVector Origin = Shooter->GetActorLocation() + Shooter->GetActorForwardVector() * 60.f;
	if (const USLCombatComponent* Combat = Shooter->FindComponentByClass<USLCombatComponent>())
	{
		FVector BladeMid, BladeDir;
		if (Combat->GetBladePoint(0.5f, BladeMid, BladeDir)) Origin = BladeMid;
	}

	FActorSpawnParameters Params;
	Params.Owner = Shooter;
	Params.Instigator = Shooter;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASLSlashProjectile* Slash = World->SpawnActor<ASLSlashProjectile>(Class ? Class.Get() : StaticClass(), Origin,
		(Victim->GetActorLocation() - Origin).Rotation(), Params);
	if (Slash) Slash->Fire(Shooter, Victim, InDamage, InEffect);
	return Slash;
}

void ASLSlashProjectile::Fire(ASLCharacterBase* InInstigator, AActor* InTarget, float InDamage,
	TSubclassOf<UGameplayEffect> InEffect)
{
	SlashInstigator = InInstigator;
	Target = InTarget;
	Damage = InDamage;
	DamageEffect = InEffect;

	// Hedefin göğsüne doğru düz çizgi
	const FVector Aim = InTarget ? InTarget->GetActorLocation() : GetActorLocation() + GetActorForwardVector() * 1000.f;
	const FVector Direction = (Aim - GetActorLocation()).GetSafeNormal();
	SetActorRotation(Direction.Rotation());

	Collision->OnComponentBeginOverlap.AddDynamic(this, &ASLSlashProjectile::OnOverlap);
	Movement->SetUpdatedComponent(Collision);
	Movement->Activate(true);
	Movement->Velocity = Direction * Speed;
	Movement->UpdateComponentVelocity();

	if (UNiagaraSystem* Asset = SLFeedbackFX::LoadKept(Visual))
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(Asset, Collision, NAME_None, FVector::ZeroVector,
			VisualRotation, FVector(VisualScale), EAttachLocation::KeepRelativeOffset, true,
			ENCPoolMethod::None);
	}
	SetLifeSpan(Lifetime);

	// Yakın mesafeden atıldıysa hedef zaten içimizde olabilir
	if (InTarget && Collision->IsOverlappingActor(InTarget)) Strike();
}

void ASLSlashProjectile::OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// Yalnızca hedef: oyuncunun kendisi, başka düşmanlar, kılıçlar geçer
	if (!bDone && OtherActor && OtherActor == Target.Get()) Strike();
}

void ASLSlashProjectile::Strike()
{
	bDone = true;
	AActor* Victim = Target.Get();
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Victim);
	UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SlashInstigator.Get());
	const bool bTargetAlive = TargetASC && !TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Dead);

	// Oyuncunun dalgası öldürmez: son vuruş kılıçla gelsin (fatal attack)
	const ASLCharacterBase* VictimChar = Cast<ASLCharacterBase>(Victim);
	const ASLCharacterBase* Source = SlashInstigator.Get();
	const float Dealt = Source && Source->IsPlayerControlled() && VictimChar
		? USLFinisherAbility::NonLethalDamage(Damage, VictimChar->GetHealth()) : Damage;
	// Bloklanamaz: ResolveHit yok, hasar doğrudan
	if (bTargetAlive && SLDamage::Apply(SourceASC, TargetASC, DamageEffect, Dealt, this))
	{
		FGameplayCueParameters Cue;
		Cue.Location = Victim->GetActorLocation();
		Cue.Normal = -GetActorForwardVector();
		Cue.Instigator = SlashInstigator.Get();
		TargetASC->ExecuteGameplayCue(SLGameplayTags::GameplayCue_Hit, Cue);
	}
	InterruptVictim(Victim);   // hasardan sonra: öldüyse dokunmaz
	if (UNiagaraSystem* Impact = SLFeedbackFX::LoadKept(ImpactEffect))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Impact, Victim ? Victim->GetActorLocation() : GetActorLocation(),
			GetActorRotation());
	}
	Destroy();
}

void ASLSlashProjectile::InterruptVictim(AActor* Victim)
{
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Victim);
	if (!TargetASC || TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Dead)) return;
	// Saldırısını keser; darbe tepkisine hasar yolu karar verir (sendeleme, yerde, zırh, ölüm)
	const FGameplayTagContainer AttackTags(SLGameplayTags::Ability_Attack);
	TargetASC->CancelAbilities(&AttackTags);
}
