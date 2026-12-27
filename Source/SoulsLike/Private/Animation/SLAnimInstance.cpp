// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/SLAnimInstance.h"

#include "KismetAnimationLibrary.h"
#include "Animation/AnimClassInterface.h"
#include "Animation/BlendSpace1D.h"
#include "AnimNodes/AnimNode_BlendSpacePlayer.h"
#include "Characters/SLCharacterBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Combat/SLCinematics.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLPresentationSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	const FName AnimFootLeft(TEXT("foot_l"));
	const FName AnimFootRight(TEXT("foot_r"));
	constexpr float AnimFootPitchJitter = 0.06f;
}

void USLAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	if (const ASLCharacterBase* CharacterBase = Cast<ASLCharacterBase>(TryGetPawnOwner()))
	{
		if (CharacterBase->GetFreeBlendSpace()) FreeBlendSpace = CharacterBase->GetFreeBlendSpace();
		if (CharacterBase->GetStrafeBlendSpace()) StrafeBlendSpace = CharacterBase->GetStrafeBlendSpace();
	}
	ApplyBlendSpacesToNodes(this, FreeBlendSpace, StrafeBlendSpace);
}

int32 USLAnimInstance::ApplyBlendSpacesToNodes(UAnimInstance* Instance, UBlendSpace* Free, UBlendSpace* Strafe)
{
	// ABP'deki Blend Space Player düğümleri sabit bir varlığa bağlı: hepsi aynı ABP'yi kullandığı için
	// karakterin kendi blend space'ini (oyuncu: Person_3 duruşu) bu örnekteki düğüme biz veririz.
	// Tek eksenli (hız) düğüm serbest yürüme, iki eksenli (yön + hız) düğüm kilitli yürüme.
	const IAnimClassInterface* AnimClass = Instance ? IAnimClassInterface::GetFromClass(Instance->GetClass()) : nullptr;
	if (!AnimClass) return 0;
	int32 Applied = 0;
	for (const FStructProperty* NodeProp : AnimClass->GetAnimNodeProperties())
	{
		if (!NodeProp || !NodeProp->Struct->IsChildOf(FAnimNode_BlendSpacePlayer::StaticStruct())) continue;
		FAnimNode_BlendSpacePlayer* Node = NodeProp->ContainerPtrToValuePtr<FAnimNode_BlendSpacePlayer>(Instance);
		const UBlendSpace* Current = Node ? Node->GetBlendSpace() : nullptr;
		if (!Current) continue;
		UBlendSpace* Wanted = Current->IsA<UBlendSpace1D>() ? Free : Strafe;
		if (Wanted && Wanted != Current && Node->SetBlendSpace(Wanted)) ++Applied;
	}
	return Applied;
}

void USLAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	
	ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
	if (!Character) return;
	
	GroundSpeed = Character->GetVelocity().Size2D();
	
	Direction = UKismetAnimationLibrary::CalculateDirection(Character->GetVelocity(), Character->GetActorRotation());
	
	bIsMoving = GroundSpeed > 3.f;
	
	bIsFalling = Character->GetCharacterMovement()->IsFalling();
	
	ASLCharacterBase* CharacterBase = Cast<ASLCharacterBase>(Character);
	bIsStrafing = CharacterBase && CharacterBase->IsStrafing();
	
	UpdateFootsteps(Character, DeltaSeconds);
}

void USLAnimInstance::UpdateFootsteps(const ACharacter* Character, float DeltaSeconds)
{
	// Montaj (saldırı, takla) kendi sesini taşır; havada adım yok
	const bool bWalking = !bIsFalling && !IsAnyMontagePlaying() && Character->GetWorld() && Character->GetWorld()->IsGameWorld();
	const float Speed = bWalking ? GroundSpeed : 0.f;
	if (!SLCinematics::AdvanceFootstep(FootstepTravelled, Speed, DeltaSeconds, SLCinematics::FootstepStride(Speed))) return;

	const USLPresentationSettings* Settings = GetDefault<USLPresentationSettings>();
	USoundBase* Step = SLFeedbackFX::LoadNoRepeat(Settings->FootstepSounds, LastFootstep);
	if (!Step) return;
	bLeftFoot = !bLeftFoot;
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const FName Foot = bLeftFoot ? AnimFootLeft : AnimFootRight;
	const FVector Where = Mesh && Mesh->DoesSocketExist(Foot) ? Mesh->GetSocketLocation(Foot) : Character->GetActorLocation();
	UGameplayStatics::PlaySoundAtLocation(this, Step, Where, Settings->FootstepVolume,
		1.f + FMath::FRandRange(-AnimFootPitchJitter, AnimFootPitchJitter));
}
