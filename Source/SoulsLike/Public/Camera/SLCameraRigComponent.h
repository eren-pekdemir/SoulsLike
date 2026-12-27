// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SLCameraRigComponent.generated.h"

class UCameraComponent;
class USpringArmComponent;

// Kameranın bir duruşu: kol uzunluğu, omuz kayması, görüş alanı
USTRUCT(BlueprintType)
struct FSLCameraProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float ArmLength = 260.f;

	// Kolun ucundaki kayma: Y sağa (karakter ekranın soluna), Z yukarı
	UPROPERTY(EditAnywhere)
	FVector SocketOffset = FVector(0.f, 40.f, 45.f);

	UPROPERTY(EditAnywhere, meta = (ClampMin = "40", ClampMax = "120"))
	float FieldOfView = 80.f;
};

/**
 * Oyuncu kamerasının hissi: omuz üstü keşif duruşu, kilitliyken geniş dövüş duruşu, yumuşak takip,
 * önemli anlarda kısa bir görüş alanı itmesi (Kick). SpringArm ve Camera'yı sahibinde bulur.
 */
UCLASS(ClassGroup = (SoulsLike), meta = (BlueprintSpawnableComponent))
class SOULSLIKE_API USLCameraRigComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USLCameraRigComponent();

	// Görüş alanını anlık genişlet (derece); yay gibi geri döner
	void Kick(float ExtraFieldOfView);

	static USLCameraRigComponent* FindOn(const AActor* Actor);

	const FSLCameraProfile& GetExploreProfile() const { return ExploreProfile; }
	const FSLCameraProfile& GetLockedProfile() const { return LockedProfile; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "Camera")
	FSLCameraProfile ExploreProfile;

	UPROPERTY(EditAnywhere, Category = "Camera")
	FSLCameraProfile LockedProfile;   // varsayılanları constructor'da

	// Duruşlar arası geçiş hızı
	UPROPERTY(EditAnywhere, Category = "Camera", meta = (ClampMin = "0"))
	float BlendSpeed = 4.f;

	// Karakteri takip gecikmesi (büyük = sıkı takip)
	UPROPERTY(EditAnywhere, Category = "Camera", meta = (ClampMin = "0"))
	float FollowLagSpeed = 12.f;

	// Kick'in geri dönme hızı
	UPROPERTY(EditAnywhere, Category = "Camera", meta = (ClampMin = "0"))
	float KickRecoverSpeed = 6.f;

private:
	bool IsLockedOn() const;

	UPROPERTY() TObjectPtr<USpringArmComponent> SpringArm;
	mutable TWeakObjectPtr<const class USLLockOnComponent> CachedLock;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;

	float LockBlend = 0.f;
	float KickFov = 0.f;
};
