// Fill out your copyright notice in the Description page of Project Settings.


#include "Camera/SLCameraRigComponent.h"

#include "Camera/CameraComponent.h"
#include "Combat/SLLockOnComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SpringArmComponent.h"

USLCameraRigComponent::USLCameraRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Kilit bileşeni kontrol yönünü PrePhysics'te ayarlar; kamera duruşu ondan sonra
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	// Kilitliyken: biraz geri ve yukarı, omuz daha açık: oyuncu ve düşman aynı kadrede.
	// PBZ gibi yakın ve dar açı: karakterler ekranda büyük görünür
	LockedProfile.ArmLength = 320.f;
	LockedProfile.SocketOffset = FVector(0.f, 60.f, 60.f);
	LockedProfile.FieldOfView = 76.f;
}

USLCameraRigComponent* USLCameraRigComponent::FindOn(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<USLCameraRigComponent>() : nullptr;
}

void USLCameraRigComponent::BeginPlay()
{
	Super::BeginPlay();

	SpringArm = GetOwner()->FindComponentByClass<USpringArmComponent>();
	Camera = GetOwner()->FindComponentByClass<UCameraComponent>();

	if (SpringArm)
	{
		// Konum yumuşak takip eder; dönüş fareye/kilide hemen uyar (gecikmeli dönüş nişanı bozar)
		SpringArm->bEnableCameraLag = true;
		SpringArm->CameraLagSpeed = FollowLagSpeed;
		SpringArm->bEnableCameraRotationLag = false;
		SpringArm->TargetArmLength = ExploreProfile.ArmLength;
		SpringArm->SocketOffset = ExploreProfile.SocketOffset;
	}
	if (Camera)
	{
		Camera->SetFieldOfView(ExploreProfile.FieldOfView);
	}
}

bool USLCameraRigComponent::IsLockedOn() const
{
	const USLLockOnComponent* Lock = USLLockOnComponent::FindCached(GetOwner(), CachedLock);
	return Lock && Lock->IsLockedOn();
}

void USLCameraRigComponent::Kick(float ExtraFieldOfView)
{
	// Üst üste gelen anlar toplanmaz, en güçlüsü kalır
	KickFov = FMath::Max(KickFov, ExtraFieldOfView);
}

void USLCameraRigComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!SpringArm || !Camera) return;

	// Hitstop ya da slow-mo kamerayı dondurmasın: gerçek zamana yakın ilerle
	const float Dilation = FMath::Max(GetOwner()->GetActorTimeDilation(), 0.05f);
	const float RealDelta = DeltaTime / Dilation;

	LockBlend = FMath::FInterpTo(LockBlend, IsLockedOn() ? 1.f : 0.f, RealDelta, BlendSpeed);
	KickFov = FMath::FInterpTo(KickFov, 0.f, RealDelta, KickRecoverSpeed);

	SpringArm->TargetArmLength = FMath::Lerp(ExploreProfile.ArmLength, LockedProfile.ArmLength, LockBlend);
	SpringArm->SocketOffset = FMath::Lerp(ExploreProfile.SocketOffset, LockedProfile.SocketOffset, LockBlend);
	Camera->SetFieldOfView(FMath::Lerp(ExploreProfile.FieldOfView, LockedProfile.FieldOfView, LockBlend) + KickFov);
}
