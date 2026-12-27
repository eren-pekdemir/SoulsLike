#include "Characters/SLMovementHelpers.h"

#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

FVector SLMovement::FeetLocation(const ACharacter& Character)
{
	return Character.GetActorLocation() - FVector(0.f, 0.f, Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

TSharedRef<FRootMotionSource_ConstantForce> SLMovement::MakeDash(FName Name, const FVector& Direction, float Distance,
	float Duration, const FVector& EndVelocity)
{
	const float SafeDuration = FMath::Max(Duration, 0.01f);
	TSharedRef<FRootMotionSource_ConstantForce> Force = MakeShared<FRootMotionSource_ConstantForce>();
	Force->InstanceName = Name;
	Force->AccumulateMode = ERootMotionAccumulateMode::Override;
	Force->Priority = 10;
	Force->Force = Direction * (Distance / SafeDuration);
	Force->Duration = SafeDuration;
	Force->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	Force->FinishVelocityParams.SetVelocity = EndVelocity;
	return Force;
}

void FSLRootMotionMute::Set(const ACharacter* Character, bool bMute)
{
	UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || bMute == bMuted) return;

	if (bMute) SavedMode = Anim->RootMotionMode;
	Anim->SetRootMotionMode(bMute ? TEnumAsByte<ERootMotionMode::Type>(ERootMotionMode::IgnoreRootMotion) : SavedMode);
	bMuted = bMute;
}
