// Ölüm: bitirici duruşu, ölüm montajı, cesedin yere oturması.
// SLCharacterBase sınıfının parçası; çekirdek SLCharacterBase.cpp'de.

#include "Characters/SLCharacterBase.h"

#include "Abilities/SLAttributeSet.h"
#include "Abilities/SLPhaseShiftAbility.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatTypes.h"
#include "Combat/SLHitDirection.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/SLGameMode.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "SLGameplayTags.h"

ESLFinisherPose ASLCharacterBase::GetFinisherPose() const
{
	if (IsDead()) return ESLFinisherPose::None;

	if (AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Down))
	{
		return ESLFinisherPose::Lying;
	}

	return ESLFinisherPose::Standing;
}

void ASLCharacterBase::DieByFinisher(AActor* Killer, UAnimMontage* VictimMontage)
{
	if (IsDead()) return;

	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetHealthAttribute(), 0.f);
	Die(Killer, VictimMontage);
}

void ASLCharacterBase::Die(AActor* Killer, UAnimMontage* OverrideMontage)
{
	AbilitySystem->CancelAllAbilities();

	AbilitySystem->AddLooseGameplayTag(SLGameplayTags::State_Dead);
	Combat->PlayVoice(ESLVoice::Death);

	// Faz efektleri (kılıç alevi, aura) ölünce söner
	TInlineComponentArray<UNiagaraComponent*> Effects(this);
	for (UNiagaraComponent* Effect : Effects)
	{
		if (Effect && Effect->ComponentHasTag(USLPhaseShiftAbility::PhaseAuraTag)) Effect->Deactivate();
	}
	Combat->ClearWeaponGlow();   // önce: süresi dolunca eski kaplamayı geri yakmasın
	if (WeaponMesh) WeaponMesh->SetOverlayMaterial(nullptr);

	// Oyuncu öldü: karşılaşma baştan başlar
	if (IsPlayerControlled())
	{
		if (ASLGameMode* GameMode = GetWorld()->GetAuthGameMode<ASLGameMode>())
		{
			GameMode->NotifyPlayerDied();
		}
	}
	SettleCorpse();

	const ESLHitDirection Direction = SLCombat::GetHitDirection(this, Killer);
	UAnimMontage* DeathMontage = OverrideMontage ? OverrideMontage : SLCombat::PickMontage(Direction,
		DeathFrontMontages, DeathBackMontages, DeathLeftMontages, DeathRightMontages);
	if (DeathMontage)
	{
		PlayAnimMontage(DeathMontage);

		// Montaj biterse (Auto Blend Out açık kalmış ya da bir şey kesmiş) ölü ayağa kalkmasın:
		// bitmeye başladığı anki pozda iskeleti dondur
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			FOnMontageBlendingOutStarted OnBlendOut;
			OnBlendOut.BindUObject(this, &ASLCharacterBase::OnDeathMontageBlendingOut);
			AnimInstance->Montage_SetBlendingOutDelegate(OnBlendOut, DeathMontage);
		}
		return;
	}

	// Ölüm montajı atanmamışsa yedek: ragdoll
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
}

void ASLCharacterBase::SettleCorpse()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move->IsMovingOnGround() || !Move->CurrentFloor.IsWalkableFloor())
	{
		// Havada öldü (dalış, sıçrama): asılı kalmasın, yalnızca zemine çarparak düşsün; yere değince Landed bitirir
		GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Ignore);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		Move->Velocity = FVector(0.f, 0.f, FMath::Min(Move->Velocity.Z, 0.f));
		Move->SetMovementMode(MOVE_Falling);
		return;
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Move->DisableMovement();
}

void ASLCharacterBase::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (!IsDead()) return;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
}

void ASLCharacterBase::OnDeathMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted)
{
	GetMesh()->bPauseAnims = true;
}
