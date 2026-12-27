// Kılıç izi görseli ve savurma sesi: iz efektleri, kesik, silah parıltısı.
// SLCombatComponent sınıfının parçası; çekirdek SLCombatComponent.cpp'de.

#include "Combat/SLCombatComponent.h"

#include "Characters/SLCharacterBase.h"
#include "Combat/SLBladeSocketComponent.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLEffectTheme.h"
#include "Combat/SLFeedbackFX.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

void USLCombatComponent::PlaySlash()
{
	if (IsEnemy()) return;   // düşman saldırıları okunur kalsın: kesik yayı yalnızca oyuncuda

	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	const UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
	if (!WeaponMesh || Settings->SlashEffect.IsNull()) return;

	UNiagaraSystem* Slash = SLFeedbackFX::LoadKept(Settings->SlashEffect);
	FVector Mid, Dir;
	if (!Slash || !GetBladePoint(0.5f, Mid, Dir)) return;

	const FRotator Rotation = (Settings->SlashRotationOffset.Quaternion() * WeaponMesh->GetComponentQuat()).Rotator();
	const float Scale = Settings->SlashScale * (IsHeavySwing() ? Settings->HeavySlashScale : 1.f);
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Slash, Mid, Rotation, FVector(Scale));
}

void USLCombatComponent::PlaySwingSound()
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const bool bHeavy = IsHeavySwing();
	const TArray<TSoftObjectPtr<USoundBase>>& Sounds = bHeavy ? Settings->HeavySwingSounds : Settings->LightSwingSounds;
	// Rastgele, ama son çalan tekrar gelmesin
	USoundBase* Sound = SLFeedbackFX::LoadNoRepeat(Sounds, bHeavy ? LastHeavySwing : LastLightSwing);
	FVector Mid, Dir;
	if (!Sound || !GetBladePoint(0.5f, Mid, Dir)) return;

	const FVector2D Pitch = Settings->SwingPitchRange;
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Mid, Settings->SwingVolume,
		FMath::FRandRange(FMath::Min(Pitch.X, Pitch.Y), FMath::Max(Pitch.X, Pitch.Y)));
}

UNiagaraComponent* USLCombatComponent::GetOrCreateTrail(bool bHeavy)
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	TObjectPtr<UNiagaraComponent>& Slot = bHeavy ? HeavyTrailComponent : LightTrailComponent;
	if (Slot) return Slot;

	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
	// Düşmanın kendi rengi varsa o, yoksa genel iz
	UNiagaraSystem* System = SLFeedbackFX::LoadKept(SLFeedbackFX::ResolveTrail(GetEffectTheme(), Settings, bHeavy));
	if (!WeaponMesh || !System) return nullptr;

	// Kılıç ağzına takılı, savaş boyunca yeniden kullanılır
	const FVector AnchorLocal = FMath::Lerp(BladeStart, BladeEnd, Settings->TrailBladeAlpha);
	Slot = UNiagaraFunctionLibrary::SpawnSystemAttached(System, WeaponMesh, NAME_None, AnchorLocal,
		FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false,
		/*bAutoActivate*/ false);
	return Slot;
}

void USLCombatComponent::StartTrail()
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
	if (!WeaponMesh) return;
	if (StartCascadeTrail()) return;

	TrailComponent = GetOrCreateTrail(IsHeavyOrSkillSwing());
	if (!TrailComponent) return;

	const float BladeLength = (BladeEnd - BladeStart).Size() * WeaponMesh->GetComponentScale().GetMax();
	TrailComponent->SetVariableFloat(Settings->TrailWidthParameter,
		Settings->TrailWidth > 0.f ? Settings->TrailWidth : BladeLength);
	UpdateTrailDirection();
	TrailComponent->Activate(/*bReset*/ true);
}

void USLCombatComponent::UpdateTrailDirection()
{
	if (!TrailComponent) return;
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();

	FVector Start, End, Direction;
	if (GetBladePoint(0.f, Start, Direction) && GetBladePoint(1.f, End, Direction))
	{
		TrailComponent->SetVariableVec3(Settings->TrailDirectionParameter, Direction);
		// İki noktalı izler (ör. TrailPack) kılıç ağzını bu iki noktadan çizer
		TrailComponent->SetVariableVec3(Settings->TrailStartParameter, Start);
		TrailComponent->SetVariableVec3(Settings->TrailEndParameter, End);
	}
}

bool USLCombatComponent::StartCascadeTrail()
{
	const USLEffectTheme* Theme = GetEffectTheme();
	if (!Theme || Theme->CascadeSwingTrail.IsNull()) return false;

	if (!CascadeTrail)
	{
		const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
		UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
		UParticleSystem* Trail = SLFeedbackFX::LoadKept(Theme->CascadeSwingTrail);
		if (!WeaponMesh || !Trail) return false;

		// İz, kılıç ağzının iki ucunu soket olarak veren görünmez yardımcıya bağlanır
		BladeSockets = NewObject<USLBladeSocketComponent>(GetOwner(), TEXT("BladeSockets"));
		BladeSockets->SetBladePoints(BladeStart, BladeEnd);
		BladeSockets->SetupAttachment(WeaponMesh);
		BladeSockets->RegisterComponent();

		CascadeTrail = UGameplayStatics::SpawnEmitterAttached(Trail, BladeSockets, NAME_None, FVector::ZeroVector,
			FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false,
			EPSCPoolMethod::None, /*bAutoActivate*/ true);
		if (!CascadeTrail) return false;
	}
	CascadeTrail->BeginTrails(USLBladeSocketComponent::BladeStartSocket, USLBladeSocketComponent::BladeEndSocket,
		ETrailWidthMode_FromCentre, 1.f);
	return true;
}

const USLEffectTheme* USLCombatComponent::GetEffectTheme() const
{
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	return Character ? Character->GetEffectTheme() : nullptr;
}

void USLCombatComponent::SetSustainedTrail(bool bSustained)
{
	if (bSustainedTrail == bSustained) return;
	bSustainedTrail = bSustained;
	if (bSustained) StartTrail();
	else StopTrail();
}

void USLCombatComponent::SetWeaponGlow(UMaterialInterface* Glow, float MaxDuration)
{
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
	if (!WeaponMesh || !Glow) return;

	if (!bWeaponGlowing) PreWeaponGlowOverlay = WeaponMesh->GetOverlayMaterial();
	WeaponMesh->SetOverlayMaterial(Glow);
	bWeaponGlowing = true;
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(WeaponGlowTimer, this, &USLCombatComponent::ClearWeaponGlow,
			FMath::Max(MaxDuration, KINDA_SMALL_NUMBER), false);
	}
}

void USLCombatComponent::ClearWeaponGlow()
{
	if (const UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(WeaponGlowTimer);
	if (!bWeaponGlowing) return;
	bWeaponGlowing = false;

	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	if (UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr)
	{
		WeaponMesh->SetOverlayMaterial(PreWeaponGlowOverlay);
	}
	PreWeaponGlowOverlay = nullptr;
}

void USLCombatComponent::StopTrail()
{
	// Yeni parçacık doğmaz, var olan iz kendi ömrüyle söner
	if (TrailComponent) TrailComponent->Deactivate();
	if (CascadeTrail) CascadeTrail->EndTrails();
}
