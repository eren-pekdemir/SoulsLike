// Saldırı mıknatısı (Motion Warping): hedef seçimi, warp noktası, vuruşa kadar izleme.
// USLMeleeAttackAbility'nin parçası; çekirdek akış SLMeleeAttackAbility.cpp'de.

#include "Abilities/SLMeleeAttackAbility.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AnimNotifyState_MotionWarping.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "Characters/SLCharacterBase.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "MotionWarpingComponent.h"
#include "SLGameplayTags.h"
#include "TimerManager.h"
#include "SoulsLike.h"

namespace SLMeleeWarp
{
	// Mıknatısı görmek için konsola: SL.Magnet.Debug 1
	// Yeşil küre = seçilen hedef, mavi küre = karakterin varacağı nokta, mesaj = mesafe
	TAutoConsoleVariable<int32> CVarMagnetDebug(
		TEXT("SL.Magnet.Debug"), 0,
		TEXT("Saldırı mıknatısının hedefini ve warp noktasını çiz (1 = açık)."));
}

FVector USLMeleeAttackAbility::ComputeWarpLocation(const FVector& AvatarLocation, const FVector& TargetLocation,
	float StopDistance, float SideOffset, FVector& OutFacing, float MinAdvance)
{
	FVector ToTarget = TargetLocation - AvatarLocation;
	ToTarget.Z = 0.f;
	const float Dist = ToTarget.Size();
	const FVector Dir = Dist > KINDA_SMALL_NUMBER ? ToTarget / Dist : FVector::ForwardVector;

	// Hedef sağda kalsın diye yüz o açı kadar sola döner; boss çizgide, hedefe Reach uzaklıkta durur
	const float Reach = FMath::Sqrt(FMath::Square(StopDistance) + FMath::Square(SideOffset));
	const float TurnLeft = FMath::Atan2(SideOffset, StopDistance);
	OutFacing = Dir.RotateAngleAxisRad(-TurnLeft, FVector::UpVector);

	// Hedefin kılıç menzili kadar önüne: içinden geçmez, ıskalamaz.
	// Zaten daha yakınsa geri itmeyelim, yerinde dönsün. Nokta karakterin tam üstünde olursa
	// "Facing" dönüşü yön bulamaz (yüz başka yere bakar), o yüzden hedefe doğru birkaç cm ileri koy.
	// Tam varış mesafesindeyken de aynı noktayı versin (her karede yeniden hesaplanıyor)
	constexpr float InPlaceNudge = 5.f;
	constexpr float ArriveTolerance = 1.f;
	if (Dist > Reach - ArriveTolerance) return TargetLocation - Dir * Reach;

	// Yakında: en az MinAdvance ilerler (kök hareketi görünsün) ama hedefin içine girmez
	constexpr float MinGapToTarget = 80.f;
	const float Advance = FMath::Max(InPlaceNudge, FMath::Min(MinAdvance, Dist - MinGapToTarget));
	return AvatarLocation + Dir * Advance;
}

void USLMeleeAttackAbility::CompensatePostWarp(FVector& InOutLocation, FVector& InOutFacing, const FVector& PostTranslation, float PostYaw)
{
	const FRotator FacingAtWarpEnd(0.f, InOutFacing.Rotation().Yaw - PostYaw, 0.f);
	InOutLocation -= FacingAtWarpEnd.RotateVector(FVector(PostTranslation.X, PostTranslation.Y, 0.f));
	InOutFacing = FacingAtWarpEnd.Vector();
}

bool USLMeleeAttackAbility::FindNextHitTiming(const UAnimMontage* Montage, float FromTime, float& OutWarpEnd, float& OutHitTime)
{
	if (!Montage) return false;
	constexpr float StartSlack = 0.02f;
	float TraceStart = TNumericLimits<float>::Max();
	float TraceLength = 0.f;
	for (const FAnimNotifyEvent& Notify : Montage->Notifies)
	{
		if (!Notify.NotifyStateClass || !Notify.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>()) continue;
		const float Start = Notify.GetTriggerTime();
		if (Start + StartSlack < FromTime || Start >= TraceStart) continue;
		TraceStart = Start;
		TraceLength = Notify.GetDuration();
	}
	if (TraceStart == TNumericLimits<float>::Max()) return false;
	OutHitTime = TraceStart + TraceLength * 0.5f;

	OutWarpEnd = -1.f;
	for (const FAnimNotifyEvent& Notify : Montage->Notifies)
	{
		if (!Notify.NotifyStateClass || !Notify.NotifyStateClass->IsA<UAnimNotifyState_MotionWarping>()) continue;
		if (Notify.GetTriggerTime() >= OutHitTime) continue;
		OutWarpEnd = FMath::Max(OutWarpEnd, Notify.GetEndTriggerTime());
	}
	if (OutWarpEnd < 0.f) return false;
	OutWarpEnd = FMath::Min(OutWarpEnd, OutHitTime);
	return true;
}

bool USLMeleeAttackAbility::GetPostWarpMotion(FVector& OutTranslation, float& OutYaw) const
{
	OutTranslation = FVector::ZeroVector;
	OutYaw = 0.f;
	const ACharacter* Avatar = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	const USkeletalMeshComponent* Mesh = Avatar ? Avatar->GetMesh() : nullptr;
	if (!Mesh || !GetActiveSteps().IsValidIndex(ComboIndex)) return false;
	const UAnimMontage* Montage = GetActiveSteps()[ComboIndex].Montage;
	const UAnimInstance* Anim = Mesh->GetAnimInstance();
	const float Position = Anim && Anim->Montage_IsPlaying(Montage) ? Anim->Montage_GetPosition(Montage) : 0.f;

	float WarpEnd = 0.f, HitTime = 0.f;
	if (!FindNextHitTiming(Montage, Position, WarpEnd, HitTime) || WarpEnd >= HitTime) return false;
	const FTransform Motion = Montage->ExtractRootMotionFromTrackRange(WarpEnd, HitTime, FAnimExtractContext());

	// Mesh uzayından aktör uzayına (mesh dönüşü ve ölçeğiyle, kök hareketinin dünyaya çevrildiği gibi)
	const FTransform MeshToActor = Mesh->GetRelativeTransform();
	OutTranslation = MeshToActor.TransformVector(Motion.GetTranslation()) * Avatar->GetActorScale3D().X;
	OutYaw = Motion.GetRotation().Rotator().Yaw;
	if (SLMeleeWarp::CVarMagnetDebug.GetValueOnGameThread() > 1)
	{
		UE_LOG(LogSoulsLike, Display, TEXT("[Warp] %s pos %.2f warpEnd %.2f hit %.2f raw %s -> actor %s yaw %.0f meshrel %s"),
			*GetNameSafe(Montage), Position, WarpEnd, HitTime, *Motion.GetTranslation().ToCompactString(),
			*OutTranslation.ToCompactString(), OutYaw, *MeshToActor.Rotator().ToCompactString());
	}
	return true;
}

void USLMeleeAttackAbility::UpdateWarpTarget(const FSLAttackStep& Step)
{
	const ASLCharacterBase* Avatar = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	WarpTarget = Avatar ? Avatar->FindMeleeTarget(MagnetRange, MagnetMaxAngle) : nullptr;
	WarpStopDistance = Step.WarpStopDistance;
	WarpSideOffset = Step.WarpSideOffset;
	WarpMinAdvance = Step.WarpMinAdvance;
	ApplyWarp(SLMeleeWarp::CVarMagnetDebug.GetValueOnGameThread() > 0);
}

void USLMeleeAttackAbility::TrackWarpTarget()
{
	if (WarpTarget.IsValid()) ApplyWarp(/*bDebug*/ false);
	else GetWorld()->GetTimerManager().ClearTimer(TrackTimer);
}

float USLMeleeAttackAbility::GetWarpHeight() const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	return Avatar ? Avatar->GetActorLocation().Z : 0.f;
}

void USLMeleeAttackAbility::ApplyWarp(bool bDebug) const
{
	ASLCharacterBase* Avatar = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	UMotionWarpingComponent* Warping = Avatar ? Avatar->GetMotionWarping() : nullptr;
	if (!Warping) return;

	const AActor* Target = WarpTarget.Get();
	if (!Target)
	{
		if (bDebug)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Orange,
				FString::Printf(TEXT("Miknatis: hedef yok (menzil %.0f, aci %.0f)"), MagnetRange, MagnetMaxAngle));
		}
		// Hedef yok: montajdaki warp penceresi boşa düşer, saldırı kendi kök hareketiyle oynar.
		// Oyuncu yön tuşuna basıyorsa vuruş sırasında o yöne döner (BeginInputSteer)
		Warping->RemoveWarpTarget(WarpTargetName);
		return;
	}

	const float Dist = FVector::Dist2D(Target->GetActorLocation(), Avatar->GetActorLocation());
	FVector Facing;
	FVector Location = ComputeWarpLocation(Avatar->GetActorLocation(), Target->GetActorLocation(),
		WarpStopDistance, WarpSideOffset, Facing, WarpMinAdvance);

	// Warp bittikten sonra kesiğe kadar animasyon kendi de döner (dönerek kesen hamleler): yüzü ona göre önceden çevir.
	// Öteleme bilerek telafi edilmez: kılıç kavsi yakın hedefi de keser (SweepArcInside), geri çekmek ıskaya yol açıyordu.
	FVector PostTranslation;
	float PostYaw = 0.f;
	if (GetPostWarpMotion(PostTranslation, PostYaw)) CompensatePostWarp(Location, Facing, FVector::ZeroVector, PostYaw);

	const FVector WarpLocation(Location.X, Location.Y, GetWarpHeight());
	Warping->AddOrUpdateWarpTargetFromLocationAndRotation(WarpTargetName, WarpLocation, Facing.Rotation());

	if (bDebug)
	{
		DrawDebugSphere(Avatar->GetWorld(), Target->GetActorLocation(), 40.f, 12, FColor::Green, false, 1.5f);
		DrawDebugSphere(Avatar->GetWorld(), WarpLocation, 25.f, 12, FColor::Blue, false, 1.5f);
		DrawDebugLine(Avatar->GetWorld(), Avatar->GetActorLocation(), WarpLocation, FColor::Blue, false, 1.5f, 0, 2.f);
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Green,
			FString::Printf(TEXT("Miknatis: %s, mesafe %.0f, gidilecek %.0f"), *Target->GetName(), Dist,
				FVector::Dist2D(Avatar->GetActorLocation(), WarpLocation)));
	}
}
