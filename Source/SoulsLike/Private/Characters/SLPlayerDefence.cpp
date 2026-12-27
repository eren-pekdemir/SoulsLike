// Savunma: kaçış, kaçış ödülü, blok.
// SLPlayerCharacter sınıfının parçası; çekirdek SLPlayerCharacter.cpp'de.

#include "Characters/SLPlayerCharacter.h"

#include "Abilities/SLAbilityQuery.h"
#include "Abilities/SLDashAbility.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Combat/SLLockOnComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SLGameplayTags.h"

bool ASLPlayerCharacter::EarnsEvadeSlash(const AActor* Attacker)
{
	const USLMeleeAttackAbility* Attack = SLAbilityQuery::FindActive<USLMeleeAttackAbility>(
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Attacker));
	return Attack && Attack->GetCurrentHitColor() == ESLAttackColor::Red;
}

bool ASLPlayerCharacter::DodgedSince(float Time) const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(this);
	return (ASC && ASC->HasMatchingGameplayTag(SLGameplayTags::State_Dodging)) || LastDodgeEndTime >= Time;
}

void ASLPlayerCharacter::OnAttackEvaded(AActor* Attacker)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (!Attacker || IsDead() || Now - LastPhantomStepTime < 0.5f) return;   // bir atılmada bir kez
	LastPhantomStepTime = Now;

	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();

	// Kırmızıdan kaçış: ışınlanma yok; kaçtığı yerden havalanır, havadan kesik atar, düşmana dalar
	if (EarnsEvadeSlash(Attacker))
	{
		// Atılmayı bitir: kök hareketi dursun, hemen saldırılabilsin (atılma saldırısı değil normal saldırı)
		GetCharacterMovement()->RemoveRootMotionSource(USLDashAbility::RootMotionName);
		UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
		SLAbilityQuery::CancelActive(ASC, USLDodgeAbility::StaticClass());
		// Takla zinciri de sıfırlansın: karşı kesikten sonraki basış takla olup uzaklaştırmasın
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (USLDashAbility* Dash = Cast<USLDashAbility>(Spec.GetPrimaryInstance()))
			{
				Dash->ResetChain();
			}
		}
		LastDodgeEndTime = -100.f;
		if (BufferedAbility == DodgeAbility) BufferedAbility = nullptr;   // çift basış: ikinci kaçış düşmesin

		// Kırmızıdan kaçış saldıranın Sha Chi'sini eritir ve onu sendeletir
		if (ASLCharacterBase* AttackerChar = Cast<ASLCharacterBase>(Attacker)) AttackerChar->ReceiveEvaded(this);
		GetCharacterMovement()->StopMovementImmediately();
		// Karşı kesik saldırana dönük başlasın (kaçış yönü ne olursa olsun)
		FVector ToAttacker = Attacker->GetActorLocation() - GetActorLocation();
		ToAttacker.Z = 0.f;
		if (!ToAttacker.IsNearlyZero()) SetActorRotation(FRotator(0.f, ToAttacker.Rotation().Yaw, 0.f));
		AddFocus(Feel->PerfectDodgeFocus);
		if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(this))
		{
			Moments->PlayPerfectDodgeMoment(this);
		}
		FGameplayEventData Payload;
		Payload.Instigator = Attacker;
		UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(this, SLGameplayTags::Event_EvadeSlash, Payload);
		return;
	}

	// Diğer vuruşlardan kusursuz kaçış: ışınlanma yok, atılma kendi yolunda sürer; ödül odak ve kısa an
	AddFocus(Feel->PerfectDodgeFocus);
	if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(this))
	{
		Moments->PlayPerfectDodgeMoment(this);
	}
}

void ASLPlayerCharacter::Dodge(const FInputActionValue& Value)
{
	TryActivateOrBuffer(DodgeAbility);
}

void ASLPlayerCharacter::BlockStarted(const FInputActionValue& Value)
{
	PressBlock();
}

void ASLPlayerCharacter::PressBlock()
{
	bBlockHeld = true;
	// O an başlayamazsa (kılıç sallanıyor, kaçış sürüyor) tuş basılı kaldıkça ilk fırsatta başlar (Tick)
	TryStartBlock();
}

bool ASLPlayerCharacter::TryStartBlock()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!BlockAbility || !ASC) return false;
	ASC->TryActivateAbilityByClass(BlockAbility);
	if (!ASC->HasMatchingGameplayTag(SLGameplayTags::State_Blocking)) return false;
	FaceBlockThreat();
	return true;
}

void ASLPlayerCharacter::FaceBlockThreat()
{
	// Kilitliyse hedef, değilse yakındaki en yakın canlı düşman: blok/parry önden tutar, yandan kaçmasın
	const AActor* Threat = LockComponent ? LockComponent->GetTarget() : nullptr;
	if (!Threat)
	{
		float BestDistSq = FMath::Square(BlockFaceRange);
		for (TActorIterator<ASLEnemyCharacter> It(GetWorld()); It; ++It)
		{
			if (It->IsDead()) continue;
			const float DistSq = FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation());
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Threat = *It;
			}
		}
	}
	if (!Threat) return;
	const FVector ToThreat = (Threat->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (!ToThreat.IsNearlyZero()) SetActorRotation(FRotator(0.f, ToThreat.Rotation().Yaw, 0.f));
}

void ASLPlayerCharacter::BlockReleased(const FInputActionValue& Value)
{
	ReleaseBlock();
}

void ASLPlayerCharacter::ReleaseBlock()
{
	bBlockHeld = false;
	// GA_Block bunu dinler ve montajın "End" bölümüne atlar
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		this, SLGameplayTags::Event_Input_BlockReleased, FGameplayEventData());
}
