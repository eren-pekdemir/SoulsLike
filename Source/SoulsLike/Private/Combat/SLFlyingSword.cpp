// Fill out your copyright notice in the Description page of Project Settings.

#include "Combat/SLFlyingSword.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLBladeSocketComponent.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLDamage.h"
#include "Combat/SLEffectTheme.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLFlyingSwordRules.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "SLGameplayTags.h"
#include "Camera/CameraShakeBase.h"
#include "GameFramework/PlayerController.h"

namespace
{
	// Atılırken dokunulmaz mı (tam zamanında kaçış)
	bool FlyingSwordTargetIsEvading(const UAbilitySystemComponent* ASC)
	{
		return ASC && ASC->HasMatchingGameplayTag(SLGameplayTags::State_Invulnerable)
			&& ASC->HasMatchingGameplayTag(SLGameplayTags::State_Dodging);
	}

	const USLEffectTheme* FlyingSwordThemeOf(const ASLCharacterBase* Character)
	{
		return Character ? Character->GetEffectTheme() : nullptr;
	}
}

ASLFlyingSword::ASLFlyingSword()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // yalnızca meteor kavisinde

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(25.f);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // yuvada beklerken kimseye değmez
	Collision->SetGenerateOverlapEvents(true);
	RootComponent = Collision;

	Blade = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Blade"));
	Blade->SetupAttachment(Collision);
	Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blade->SetCastShadow(false);

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(Collision);
	GlowLight->SetLightColor(FLinearColor(1.f, 0.08f, 0.03f));
	GlowLight->SetIntensity(8000.f);
	GlowLight->SetAttenuationRadius(450.f);
	GlowLight->SetCastShadows(false);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bAutoActivate = false;
	Movement->InitialSpeed = 0.f;
	Movement->Velocity = FVector::ZeroVector;   // yuvada hareketsiz
}

void ASLFlyingSword::Init(ASLCharacterBase* InInstigator, UStaticMesh* BladeMesh, const FVector& BladeStart,
	const FVector& BladeEnd, float InDamage, TSubclassOf<UGameplayEffect> InDamageEffect)
{
	SwordInstigator = InInstigator;
	Damage = InDamage;
	DamageEffect = InDamageEffect;

	// Kılıç ağzı aktörün +X'ine baksın, ortası aktörün merkezinde dursun
	const FVector BladeAxis = (BladeEnd - BladeStart).GetSafeNormal();
	const FQuat ToForward = BladeAxis.IsZero() ? FQuat::Identity : FRotationMatrix::MakeFromX(BladeAxis).ToQuat().Inverse();
	Blade->SetStaticMesh(BladeMesh);
	Blade->SetRelativeRotation(ToForward);
	Blade->SetRelativeScale3D(FVector(BladeScale));
	Blade->SetRelativeLocation(-ToForward.RotateVector((BladeStart + BladeEnd) * 0.5f) * BladeScale);
	if (GlowMaterial) Blade->SetOverlayMaterial(GlowMaterial);
	Collision->SetSphereRadius(25.f * FMath::Max(1.f, BladeScale * 0.7f));

	// Boss'un kırmızı-siyah izi (temasında Cascade izi varsa) kılıç ağzının iki ucundan çizilir
	const USLEffectTheme* Theme = FlyingSwordThemeOf(InInstigator);
	UParticleSystem* TrailAsset = Theme ? SLFeedbackFX::LoadKept(Theme->CascadeSwingTrail) : nullptr;
	if (TrailAsset && BladeMesh)
	{
		BladeSockets = NewObject<USLBladeSocketComponent>(this, TEXT("BladeSockets"));
		BladeSockets->SetBladePoints(BladeStart, BladeEnd);
		BladeSockets->SetupAttachment(Blade);
		BladeSockets->RegisterComponent();
		Trail = UGameplayStatics::SpawnEmitterAttached(TrailAsset, BladeSockets, NAME_None, FVector::ZeroVector,
			FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false,
			EPSCPoolMethod::None, /*bAutoActivate*/ true);
	}
}

void ASLFlyingSword::Launch(const FVector& TargetLocation)
{
	if (bLaunched) return;
	bLaunched = true;

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Collision->OnComponentBeginOverlap.AddDynamic(this, &ASLFlyingSword::OnOverlap);
	Movement->OnProjectileStop.AddDynamic(this, &ASLFlyingSword::OnStopped);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	if (MeteorHeight > 0.f)
	{
		// Meteor: önce havaya kavis, sonra hedefe dik dalış (Tick sürer, kavis bitince düz devam)
		CurveStart = GetActorLocation();
		CurveEnd = TargetLocation;
		CurveControl = SLFlyingSwordRules::MeteorControlPoint(CurveStart, CurveEnd, MeteorHeight, MeteorApexAt);
		float Length = 0.f;
		FVector Prev = CurveStart;
		for (int32 i = 1; i <= 12; ++i)
		{
			const FVector P = SLFlyingSwordRules::BezierPoint(CurveStart, CurveControl, CurveEnd, i / 12.f);
			Length += FVector::Dist(Prev, P);
			Prev = P;
		}
		CurveDuration = FMath::Max(Length / Speed, 0.05f);
		CurveElapsed = 0.f;
		SetActorRotation(SLFlyingSwordRules::BezierTangent(CurveStart, CurveControl, CurveEnd, 0.f).Rotation());
		SetActorTickEnabled(true);
	}
	else
	{
		StartStraightFlight((TargetLocation - GetActorLocation()).GetSafeNormal());
	}

	SpawnFlightEffect();
	if (Trail)
	{
		Trail->BeginTrails(USLBladeSocketComponent::BladeStartSocket, USLBladeSocketComponent::BladeEndSocket,
			ETrailWidthMode_FromCentre, 1.f);
	}
	SetLifeSpan(Lifetime + CurveDuration);
}

void ASLFlyingSword::StartStraightFlight(const FVector& Direction)
{
	SetActorRotation(Direction.Rotation());
	Movement->SetUpdatedComponent(Collision);
	Movement->Activate(true);
	Movement->Velocity = Direction * Speed;
	Movement->UpdateComponentVelocity();
}

void ASLFlyingSword::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDone || CurveDuration <= 0.f) return;

	CurveElapsed += DeltaSeconds;
	const float Alpha = FMath::Min(CurveElapsed / CurveDuration, 1.f);
	const FVector Tangent = SLFlyingSwordRules::BezierTangent(CurveStart, CurveControl, CurveEnd, Alpha);
	FHitResult Hit;
	SetActorLocationAndRotation(SLFlyingSwordRules::BezierPoint(CurveStart, CurveControl, CurveEnd, Alpha),
		Tangent.Rotation(), /*bSweep*/ true, &Hit);
	if (bDone) return;   // süpürürken birine değdi
	if (Hit.bBlockingHit)
	{
		OnStopped(Hit);   // duvar / zemin
		return;
	}
	if (Alpha >= 1.f)
	{
		// Hedef kaçtıysa aynı dalış yönünde düz devam eder, yere çarpınca kırılır
		CurveDuration = 0.f;
		SetActorTickEnabled(false);
		StartStraightFlight(Tangent.GetSafeNormal());
	}
}

void ASLFlyingSword::OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bDone) return;
	ASLCharacterBase* Target = Cast<ASLCharacterBase>(OtherActor);
	const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OtherActor);
	const bool bEvading = FlyingSwordTargetIsEvading(TargetASC);

	// Kaçışla geçilen kılıç yalnızca içinden geçer: OnAttackEvaded (hayalet adım) oyuncuyu uzaktaki
	// boss'un arkasına ışınlardı, uzak saldırı için değil
	if (SLFlyingSwordRules::ShouldPassThrough(Target, SwordInstigator.Get(), OtherActor && OtherActor->IsA<ASLFlyingSword>(),
		bEvading))
	{
		return;
	}
	// Ölü ya da başka bir nedenle dokunulmaz: geç
	if (!TargetASC || TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Invulnerable)
		|| TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Dead))
	{
		return;
	}

	FHitResult Hit = SweepResult;
	if (!bFromSweep || Hit.ImpactPoint.IsNearlyZero())
	{
		Hit.ImpactPoint = Target->GetActorLocation();
		Hit.ImpactNormal = -GetActorForwardVector();
	}
	Strike(Target, Hit);
}

void ASLFlyingSword::Strike(ASLCharacterBase* Target, const FHitResult& Hit)
{
	bDone = true;
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);

	FGameplayCueParameters Cue;
	Cue.Location = Hit.ImpactPoint;
	Cue.Normal = Hit.ImpactNormal;
	Cue.Instigator = SwordInstigator.Get();

	const ESLHitResult Result = Target->ResolveHit(this, ESLAttackType::Light, /*bUnblockable*/ false);
	if (SLFlyingSwordRules::ShouldShatter(Result))
	{
		// Blok / parry: kılıç kırılır, metal "ting"
		TargetASC->ExecuteGameplayCue(Result == ESLHitResult::Parried ? SLGameplayTags::GameplayCue_Parry
			: SLGameplayTags::GameplayCue_Block, Cue);
		// Normal block gibi: savunan kılıcın geldiği yönde geri kayar, kamerası sarsılır
		if (Result == ESLHitResult::Blocked)
		{
			const FVector Travel = GetVelocity().IsNearlyZero() ? GetActorForwardVector() : GetVelocity().GetSafeNormal();
			Target->ApplyPushback(Target->GetActorLocation() - Travel * 100.f, BlockPushDistance);
		}
		APlayerController* PC = Cast<APlayerController>(Target->GetController());
		if (PC && BlockShake) PC->ClientStartCameraShake(BlockShake, BlockShakeScale);
	}
	else
	{
		SLDamage::Apply(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SwordInstigator.Get()), TargetASC,
			DamageEffect, Damage, this);
		TargetASC->ExecuteGameplayCue(SLGameplayTags::GameplayCue_Hit, Cue);
	}
	Shatter(Hit.ImpactPoint);
}

void ASLFlyingSword::OnStopped(const FHitResult& Hit)
{
	if (bDone) return;
	bDone = true;
	Shatter(Hit.ImpactPoint.IsNearlyZero() ? GetActorLocation() : FVector(Hit.ImpactPoint));
}

void ASLFlyingSword::SpawnFlightEffect()
{
	// Meteor ateşi kılıçla birlikte uçar; kılıç kırılınca geride söner
	if (UParticleSystem* Cascade = Cast<UParticleSystem>(FlightEffect))
	{
		FlightFX = UGameplayStatics::SpawnEmitterAttached(Cascade, Collision, NAME_None, FVector::ZeroVector,
			FRotator::ZeroRotator, FVector(FlightEffectScale), EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ true);
	}
	else if (UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(FlightEffect))
	{
		FlightFX = UNiagaraFunctionLibrary::SpawnSystemAttached(Niagara, Collision, NAME_None, FVector::ZeroVector,
			FRotator::ZeroRotator, FVector(FlightEffectScale), EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ true,
			ENCPoolMethod::None);
	}
}

void ASLFlyingSword::Shatter(const FVector& Location)
{
	UFXSystemAsset* Impact = ImpactEffect ? ImpactEffect.Get()
		: SLFeedbackFX::LoadKept(SLFeedbackFX::ResolveImpact(FlyingSwordThemeOf(SwordInstigator.Get()), GetDefault<USLCombatFeelSettings>()));
	SLFeedbackFX::SpawnAt(this, Impact, Location, GetActorRotation(), ImpactEffect ? ImpactScale : 1.f);

	// İz ve ateş kılıçla birlikte bir anda kaybolmasın: kılıç gizlenir, efektler kendi ömrüyle söner
	Blade->SetVisibility(false);
	GlowLight->SetVisibility(false);
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	if (Trail) Trail->EndTrails();
	if (FlightFX) FlightFX->Deactivate();
	SetLifeSpan(1.5f);
}
