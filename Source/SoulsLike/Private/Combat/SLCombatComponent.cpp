// Çekirdek: kılıç izi taraması ve isabet penceresi. Öteki parçalar: SLCombatTrail.cpp, SLCombatTelegraph.cpp, SLCombatImpact.cpp.

#include "Combat/SLCombatComponent.h"

#include "Abilities/SLAbilityQuery.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "Abilities/SLSkillAbility.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimMontage.h"
#include "Characters/SLCharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraComponent.h"
#include "SoulsLike.h"
#include "Sound/SoundBase.h"

USLCombatComponent::USLCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

namespace SLCombatComponentDebug
{
	// Oyunda konsoldan: sl.DebugWeaponTrace 1 -> kılıç izi çizilir, pencere açılış/kapanış ve isabetler log'a yazılır
	TAutoConsoleVariable<int32> CVarDebugWeaponTrace(TEXT("sl.DebugWeaponTrace"), 0,
		TEXT("1: kılıç iz pencerelerini çiz ve log'a yaz (ıskalayan vuruşları bulmak için)"));

	FString DescribeTraceOwner(const AActor* Owner)
	{
		const ACharacter* Character = Cast<ACharacter>(Owner);
		const UAnimMontage* Montage = Character ? Character->GetCurrentMontage() : nullptr;
		const FVector At = Owner ? Owner->GetActorLocation() : FVector::ZeroVector;
		return FString::Printf(TEXT("%s %s at (%.0f, %.0f, %.0f) yaw %.0f"), *GetNameSafe(Owner), *GetNameSafe(Montage),
			At.X, At.Y, At.Z, Owner ? Owner->GetActorRotation().Yaw : 0.f);
	}
}

bool USLCombatComponent::IsTraceDebugOn()
{
	return SLCombatComponentDebug::CVarDebugWeaponTrace.GetValueOnGameThread() != 0;
}

void USLCombatComponent::BeginWeaponTrace(float ExtraRadius)
{
	ActiveTraceRadius = EffectiveTraceRadius(TraceRadius, ExtraRadius);
	HitActors.Empty();
	TraceBeginTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	CaptureBladePoints(PreviousPoints);
	bTracing = true;
	DebugWindowHits = 0;
	DebugBladeBox = FBox(ForceInit);
	DebugClosestGap = TNumericLimits<float>::Max();
	DebugClosestInfo.Reset();
	if (IsTraceDebugOn())
	{
		UE_LOG(LogSoulsLike, Display, TEXT("[Trace] %s window open"), *SLCombatComponentDebug::DescribeTraceOwner(GetOwner()));
	}

	PlaySwingSound();
	if (!bSustainedTrail) StartTrail();
	PlaySlash();
	OnWeaponTraceBegan.Broadcast();
}

void USLCombatComponent::EndWeaponTrace()
{
	if (bTracing && IsTraceDebugOn())
	{
		UE_LOG(LogSoulsLike, Display, TEXT("[Trace] %s window closed, hits=%d, blade swept (local fwd/right/up) %s"),
			*SLCombatComponentDebug::DescribeTraceOwner(GetOwner()), DebugWindowHits,
			DebugBladeBox.IsValid ? *DebugBladeBox.ToString() : TEXT("nothing"));
		if (!DebugClosestInfo.IsEmpty())
		{
			UE_LOG(LogSoulsLike, Display, TEXT("[Trace] %s closest pass %s"), *GetNameSafe(GetOwner()), *DebugClosestInfo);
		}
	}
	bTracing = false;
	if (!bSustainedTrail) StopTrail();
	OnWeaponTraceEnded.Broadcast();
}

const USLMeleeAttackAbility* USLCombatComponent::FindActiveMelee() const
{
	return SLAbilityQuery::FindActive<USLMeleeAttackAbility>(
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()));
}

bool USLCombatComponent::IsHeavySwing() const
{
	const USLMeleeAttackAbility* Melee = FindActiveMelee();
	return Melee && Melee->AttackType == ESLAttackType::Heavy;
}

bool USLCombatComponent::IsHeavyOrSkillSwing() const
{
	const USLMeleeAttackAbility* Melee = FindActiveMelee();
	return Melee && (Melee->AttackType == ESLAttackType::Heavy || Melee->IsA<USLSkillAbility>());
}

void USLCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                       FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bTracing) TraceStep();
	if (bTracing || bSustainedTrail) UpdateTrailDirection();   // her yeni iz parçası kılıcın o anki yönünde açılır
	if (TelegraphStartTime >= 0.f) UpdateTelegraphFlash();
	if (HitFlashStartTime >= 0.f) UpdateHitFlash();
}

bool USLCombatComponent::GetBladePoint(float Alpha, FVector& OutPoint, FVector& OutBladeDirection) const
{
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	const UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
	if (!WeaponMesh) return false;

	const FTransform WeaponTransform = WeaponMesh->GetComponentTransform();
	const FVector Start = WeaponTransform.TransformPosition(BladeStart);
	const FVector End = WeaponTransform.TransformPosition(BladeEnd);
	OutPoint = FMath::Lerp(Start, End, FMath::Clamp(Alpha, 0.f, 1.f));
	OutBladeDirection = (End - Start).GetSafeNormal();
	return true;
}

void USLCombatComponent::CaptureBladePoints(TArray<FVector>& OutPoints) const
{
	OutPoints.Reset();
	ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	if (Character)
	{
		UStaticMeshComponent* WeaponMesh = Character->GetWeaponMesh();
		if (!WeaponMesh) return;
		
		if (PointCount < 2) return;
		
		FTransform WeaponTransform = WeaponMesh->GetComponentTransform();
		
		for (int32 i = 0; i < PointCount; ++i)
		{
			const float t = static_cast<float>(i) / (PointCount - 1);
			OutPoints.Add(WeaponTransform.TransformPosition(FMath::Lerp(BladeStart, BladeEnd, t)));
		}
	}
}

void USLCombatComponent::RecordClosestPass(const FVector& BladePoint, const FCollisionQueryParams& Params)
{
	constexpr float ProbeRadius = 200.f;
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, BladePoint, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(ProbeRadius), Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Body = Overlap.GetComponent();
		FVector Closest;
		const float Gap = Body ? Body->GetDistanceToCollision(BladePoint, Closest) : -1.f;
		if (Gap < 0.f || Gap - ActiveTraceRadius >= DebugClosestGap) continue;
		DebugClosestGap = Gap - ActiveTraceRadius;
		const FTransform Victim = Overlap.GetActor()->GetActorTransform();
		DebugClosestInfo = FString::Printf(TEXT("%s gap %.0f, blade at victim-local %s, victim at owner-local %s"),
			*GetNameSafe(Overlap.GetActor()), DebugClosestGap, *Victim.InverseTransformPosition(BladePoint).ToCompactString(),
			*GetOwner()->GetActorTransform().InverseTransformPosition(Victim.GetLocation()).ToCompactString());
	}
}

bool USLCombatComponent::SwingSweepsOver(const FVector2D& Pivot, const FVector2D& PrevTip, const FVector2D& CurTip,
	const FVector2D& Center, float Radius)
{
	auto SegmentDistance = [&Center](const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const float LengthSq = AB.SizeSquared();
		const float T = LengthSq > KINDA_SMALL_NUMBER ? FMath::Clamp(FVector2D::DotProduct(Center - A, AB) / LengthSq, 0.f, 1.f) : 0.f;
		return FVector2D::Distance(Center, A + AB * T);
	};
	if (SegmentDistance(Pivot, PrevTip) <= Radius || SegmentDistance(Pivot, CurTip) <= Radius
		|| SegmentDistance(PrevTip, CurTip) <= Radius)
	{
		return true;
	}
	// Merkez üçgenin içinde mi (kenarlara uzak ama tam içeride)
	auto Side = [](const FVector2D& A, const FVector2D& B, const FVector2D& P) { return FVector2D::CrossProduct(B - A, P - A); };
	const float S1 = Side(Pivot, PrevTip, Center);
	const float S2 = Side(PrevTip, CurTip, Center);
	const float S3 = Side(CurTip, Pivot, Center);
	return (S1 > 0.f && S2 > 0.f && S3 > 0.f) || (S1 < 0.f && S2 < 0.f && S3 < 0.f);
}

bool USLCombatComponent::HeightOverlaps(float BladeMinZ, float BladeMaxZ, float CapsuleCenterZ, float CapsuleHalfHeight)
{
	return BladeMaxZ >= CapsuleCenterZ - CapsuleHalfHeight && BladeMinZ <= CapsuleCenterZ + CapsuleHalfHeight;
}

void USLCombatComponent::SweepArcInside(const TArray<FVector>& Previous, const TArray<FVector>& Current,
	const FCollisionQueryParams& Params)
{
	if (Previous.IsEmpty() || Current.IsEmpty()) return;
	const FVector Pivot3 = GetOwner()->GetActorLocation();
	const FVector2D Pivot(Pivot3);
	const FVector2D PrevTip(Previous.Last());
	const FVector2D CurTip(Current.Last());
	float MinZ = TNumericLimits<float>::Max();
	float MaxZ = TNumericLimits<float>::Lowest();
	for (const FVector& Point : Previous) { MinZ = FMath::Min(MinZ, Point.Z); MaxZ = FMath::Max(MaxZ, Point.Z); }
	for (const FVector& Point : Current) { MinZ = FMath::Min(MinZ, Point.Z); MaxZ = FMath::Max(MaxZ, Point.Z); }

	constexpr float ArcQueryMargin = 100.f;
	const float Reach = FMath::Max(FVector2D::Distance(Pivot, PrevTip), FVector2D::Distance(Pivot, CurTip)) + ArcQueryMargin;
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Pivot3, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(Reach), Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		ACharacter* Victim = Cast<ACharacter>(Overlap.GetActor());
		if (!Victim || HitActors.Contains(Victim)) continue;
		const UCapsuleComponent* Capsule = Victim->GetCapsuleComponent();
		const FVector Center = Victim->GetActorLocation();
		if (!SwingSweepsOver(Pivot, PrevTip, CurTip, FVector2D(Center), Capsule->GetScaledCapsuleRadius())) continue;
		if (!HeightOverlaps(MinZ, MaxZ, Center.Z, Capsule->GetScaledCapsuleHalfHeight())) continue;

		FHitResult Hit;
		Hit.HitObjectHandle = FActorInstanceHandle(Victim);
		Hit.Component = Victim->GetCapsuleComponent();
		Hit.ImpactPoint = Capsule->GetComponentLocation() + (Current.Last() - Center).GetSafeNormal2D() * Capsule->GetScaledCapsuleRadius();
		Hit.ImpactPoint.Z = FMath::Clamp(Current.Last().Z, Center.Z - Capsule->GetScaledCapsuleHalfHeight(), Center.Z + Capsule->GetScaledCapsuleHalfHeight());
		Hit.Location = Hit.ImpactPoint;
		Hit.ImpactNormal = (Pivot3 - Center).GetSafeNormal2D();
		Hit.Normal = Hit.ImpactNormal;
		Hit.bBlockingHit = true;

		HitActors.Add(Victim);
		++DebugWindowHits;
		if (IsTraceDebugOn())
		{
			UE_LOG(LogSoulsLike, Display, TEXT("[Trace] %s arc hit %s"), *SLCombatComponentDebug::DescribeTraceOwner(GetOwner()),
				*GetNameSafe(Victim));
		}
		OnWeaponHit.Broadcast(Victim, Hit);
		if (!bTracing) return;
	}
}

void USLCombatComponent::TraceStep()
{
	TArray<FVector> CurrentPoints;
	CaptureBladePoints(CurrentPoints);
	if (CurrentPoints.Num() != PreviousPoints.Num())
	{
		PreviousPoints = CurrentPoints;
		return;
	}

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(GetOwner());

	const FCollisionObjectQueryParams ObjectParams(ECC_Pawn);
	const FCollisionShape Sphere = FCollisionShape::MakeSphere(ActiveTraceRadius);

	for (int32 i = 0; i < CurrentPoints.Num(); ++i)
	{
		TArray<FHitResult> Hits;
		GetWorld()->SweepMultiByObjectType(Hits, PreviousPoints[i], CurrentPoints[i],
			FQuat::Identity, ObjectParams, Sphere, Params);

		if (bDrawDebug || IsTraceDebugOn())
		{
			DrawDebugLine(GetWorld(), PreviousPoints[i], CurrentPoints[i], FColor::Yellow, false, 1.f);
			// Boss'a göre (ileri, sağ, yukarı): kılıcın gövdenin neresinden geçtiği
			DebugBladeBox += GetOwner()->GetActorTransform().InverseTransformPosition(CurrentPoints[i]);
			RecordClosestPass(CurrentPoints[i], Params);
		}

		for (const FHitResult& Hit : Hits)
		{
			AActor* Target = Hit.GetActor();
			if (!Target || HitActors.Contains(Target)) continue;

			HitActors.Add(Target);
			++DebugWindowHits;
			if (IsTraceDebugOn())
			{
				UE_LOG(LogSoulsLike, Display, TEXT("[Trace] %s hit %s"), *SLCombatComponentDebug::DescribeTraceOwner(GetOwner()),
					*GetNameSafe(Target));
			}
			OnWeaponHit.Broadcast(Target, Hit);
			if (!bTracing) return;   // vuruş saldırıyı kesti (parry, bitirici): aynı karede ikinci kurban yok

			if (bDrawDebug || IsTraceDebugOn())
			{
				DrawDebugSphere(GetWorld(), Hit.ImpactPoint, 15.f, 8, FColor::Red, false, 1.f);
			}
		}
	}

	if (IsEnemy()) SweepArcInside(PreviousPoints, CurrentPoints, Params);
	PreviousPoints = CurrentPoints;
}
