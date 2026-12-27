// Saldırı ipucu: parlama, bağırış sesi, mavi/kırmızı renk.
// SLCombatComponent sınıfının parçası; çekirdek SLCombatComponent.cpp'de.

#include "Combat/SLCombatComponent.h"

#include "Characters/SLCharacterBase.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLFeedbackFX.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"

bool USLCombatComponent::IsEnemy() const
{
	// Kim kontrol ederse etsin, düşman karakteri düşmandır (oyuncu karakteri değil)
	return GetOwner() && GetOwner()->IsA<ASLEnemyCharacter>();
}

bool USLCombatComponent::ShowsGlint(ESLAttackColor Color)
{
	return Color != ESLAttackColor::None;
}

FLinearColor USLCombatComponent::GlintColorFor(ESLAttackColor Color)
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	return Color == ESLAttackColor::Red ? Settings->GlintUnparryableColor : Settings->GlintParryableColor;
}

void USLCombatComponent::PlayTelegraph(ESLAttackColor Color, bool bFirstStep, bool bHeavyVoice)
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();

	// Ses: ağır saldırı hep, hafif saldırı olasılıkla (oyuncu da)
	if (bHeavyVoice || FMath::FRand() < Settings->AttackVoiceChance)
	{
		PlayVoice(ESLVoice::Attack);
	}

	// Görsel uyarı yalnızca düşmanda: oyuncuya neyi savuşturacağını söyler
	if (!IsEnemy()) return;
	const bool bRed = Color == ESLAttackColor::Red;

	// Görsel ipucu yalnızca renkli vuruşta (mavi = parry'le, kırmızı = kaç); sıradan vuruş parlamaz
	if (bFirstStep && ShowsGlint(Color) && !Settings->TelegraphGlint.IsNull())
	{
		const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
		UStaticMeshComponent* WeaponMesh = Character ? Character->GetWeaponMesh() : nullptr;
		UNiagaraSystem* Glint = SLFeedbackFX::LoadKept(Settings->TelegraphGlint);
		if (WeaponMesh && Glint)
		{
			const FVector TipLocal = FMath::Lerp(BladeStart, BladeEnd, Settings->GlintBladeAlpha);
			const float Scale = bRed ? Settings->GlintHeavyScale : 1.f;
			UNiagaraComponent* GlintComp = UNiagaraFunctionLibrary::SpawnSystemAttached(Glint, WeaponMesh, NAME_None,
				TipLocal, FRotator::ZeroRotator, FVector(Scale), EAttachLocation::KeepRelativeOffset,
				/*bAutoDestroy*/ true, ENCPoolMethod::None, /*bAutoActivate*/ false);
			if (GlintComp)
			{
				GlintComp->SetVariableLinearColor(Settings->GlintColorParameter, GlintColorFor(Color));
				GlintComp->Activate(/*bReset*/ true);
			}
		}
	}

	if (bFirstStep && ShowsGlint(Color)) StartTelegraphFlash(bRed);
}

void USLCombatComponent::PlayVoice(ESLVoice Voice, bool bForce)
{
	// Düşman kendi sesi yoksa genel seslerle konuşur; oyuncunun ses seti yoksa sessiz kalır
	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	const USLVoiceSet* VoiceSet = Character ? Character->GetVoiceSet() : nullptr;
	if (!IsEnemy() && !VoiceSet) return;

	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bForce && Voice != ESLVoice::Death && Now - LastVoiceTime < Settings->VoiceCooldown) return;
	if (!bForce && Voice == ESLVoice::Pain && FMath::FRand() >= Settings->PainVoiceChance) return;

	// Karakterin kendi sesi (ör. boss, oyuncu), o tür boşsa genel ayarlar
	const TArray<TSoftObjectPtr<USoundBase>>& Sounds = SLFeedbackFX::ResolveVoice(VoiceSet, Voice, Settings);

	USoundBase* Sound = SLFeedbackFX::LoadNoRepeat(Sounds, LastVoiceIndex);
	if (!Sound) return;

	LastVoiceTime = Now;
	const FVector2D Pitch = Settings->VoicePitchRange;
	// Ağızdan: kafaya yakın, karakterle birlikte hareket eder
	UGameplayStatics::SpawnSoundAttached(Sound, GetOwner()->GetRootComponent(), NAME_None,
		FVector(0.f, 0.f, 70.f), EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed*/ false,
		1.f, FMath::FRandRange(FMath::Min(Pitch.X, Pitch.Y), FMath::Max(Pitch.X, Pitch.Y)));
}

void USLCombatComponent::StartTelegraphFlash(bool bHeavy)
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	if (!Character) return;

	StopTelegraphFlash();   // önceki ipucu bitmeden yenisi geldiyse temiz başla
	const FLinearColor Color = (bHeavy ? Settings->GlintUnparryableColor : Settings->GlintParryableColor) * Settings->TelegraphGlow;

	// Kılıç ucunda yıldız: kameraya bakan, derinlikten bağımsız parlak kart
	UStaticMeshComponent* WeaponMesh = Character->GetWeaponMesh();
	UMaterialInterface* StarBase = SLFeedbackFX::LoadKept(Settings->TelegraphFlashMaterial);
	if (WeaponMesh && StarBase)
	{
		FlashMaterial = UMaterialInstanceDynamic::Create(StarBase, this);
		FlashMaterial->SetVectorParameterValue(TEXT("Color"), Color);
		FlashMaterial->SetScalarParameterValue(TEXT("Alpha"), 0.f);

		const float Size = Settings->TelegraphFlashSize * (bHeavy ? Settings->GlintHeavyScale : 1.f);
		FlashBillboard = NewObject<UMaterialBillboardComponent>(Character);
		FlashBillboard->SetupAttachment(WeaponMesh);
		FlashBillboard->SetRelativeLocation(FMath::Lerp(BladeStart, BladeEnd, Settings->GlintBladeAlpha));
		FlashBillboard->SetCastShadow(false);
		FlashBillboard->AddElement(FlashMaterial, nullptr, /*bSizeIsInScreenSpace*/ false, Size, Size, nullptr);
		FlashBillboard->RegisterComponent();
	}

	// Gövde parlaması: aynı renk, kenarlardan
	USkeletalMeshComponent* Body = Character->GetMesh();
	UMaterialInterface* OverlayBase = SLFeedbackFX::LoadKept(Settings->TelegraphOverlayMaterial);
	if (Body && OverlayBase)
	{
		OverlayMaterial = UMaterialInstanceDynamic::Create(OverlayBase, this);
		OverlayMaterial->SetVectorParameterValue(TEXT("Color"), Color);
		OverlayMaterial->SetScalarParameterValue(TEXT("Alpha"), 0.f);
		PreviousOverlay = Body->GetOverlayMaterial();
		Body->SetOverlayMaterial(OverlayMaterial);
	}

	TelegraphStartTime = GetWorld()->GetTimeSeconds();
}

void USLCombatComponent::UpdateTelegraphFlash()
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	const float Elapsed = GetWorld()->GetTimeSeconds() - TelegraphStartTime;
	if (FlashMaterial) FlashMaterial->SetScalarParameterValue(TEXT("Alpha"), SLFeedbackFX::FlashAlpha(Elapsed, Settings->TelegraphFlashTime));
	if (OverlayMaterial) OverlayMaterial->SetScalarParameterValue(TEXT("Alpha"), SLFeedbackFX::FlashAlpha(Elapsed, Settings->TelegraphOverlayTime));
	if (Elapsed >= FMath::Max(Settings->TelegraphFlashTime, Settings->TelegraphOverlayTime)) StopTelegraphFlash();
}

void USLCombatComponent::StopTelegraphFlash()
{
	if (FlashBillboard) FlashBillboard->DestroyComponent();
	FlashBillboard = nullptr;
	FlashMaterial = nullptr;

	const ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner());
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (Body && OverlayMaterial && Body->GetOverlayMaterial() == OverlayMaterial) Body->SetOverlayMaterial(PreviousOverlay);
	OverlayMaterial = nullptr;
	PreviousOverlay = nullptr;
	TelegraphStartTime = -1.f;
	HitFlashStartTime = -1.f;   // vuruş flaşı da aynı overlay yuvasında
}
