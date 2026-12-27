// Girdi ve saldırı seçimi: hangi tuş hangi yeteneği açar, zincir kapanışı, hedef seçimi.
// SLPlayerCharacter sınıfının parçası; çekirdek SLPlayerCharacter.cpp'de.

#include "Characters/SLPlayerCharacter.h"

#include "Abilities/SLAbilityQuery.h"
#include "Abilities/SLAttributeSet.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "Abilities/SLSkillAbility.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLLockOnComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "SLGameplayTags.h"

void ASLPlayerCharacter::CancelActiveAttack()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	const FGameplayAbilitySpec* Spec = SLAbilityQuery::FindActiveSpec(ASC, USLMeleeAttackAbility::StaticClass());
	const USLMeleeAttackAbility* Attack = Spec ? Cast<USLMeleeAttackAbility>(Spec->GetPrimaryInstance()) : nullptr;
	if (Attack && Attack->CanMoveCancel()) ASC->CancelAbilityHandle(Spec->Handle);
}

bool ASLPlayerCharacter::IsInDashAttackWindow() const
{
	if (!DashAttackAbility) return false;
	const bool bDodging = GetAbilitySystemComponent()->HasMatchingGameplayTag(SLGameplayTags::State_Dodging);
	return bDodging || GetWorld()->GetTimeSeconds() - LastDodgeEndTime <= DashAttackWindow;
}

void ASLPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	
	UEnhancedInputComponent* EIC = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	
	auto Bind = [this, EIC](const UInputAction* Action, ETriggerEvent Event, void (ASLPlayerCharacter::*Handler)(const FInputActionValue&))
	{
		if (Action) EIC->BindAction(Action, Event, this, Handler);
	};
	Bind(MoveAction, ETriggerEvent::Triggered, &ASLPlayerCharacter::Move);
	Bind(LookAction, ETriggerEvent::Triggered, &ASLPlayerCharacter::Look);
	Bind(LockOnAction, ETriggerEvent::Started, &ASLPlayerCharacter::LockOn);
	Bind(LightAttackAction, ETriggerEvent::Started, &ASLPlayerCharacter::LightAttack);
	Bind(HeavyAttackAction, ETriggerEvent::Started, &ASLPlayerCharacter::HeavyAttack);
	Bind(DodgeAction, ETriggerEvent::Started, &ASLPlayerCharacter::Dodge);
	Bind(BlockAction, ETriggerEvent::Started, &ASLPlayerCharacter::BlockStarted);
	Bind(BlockAction, ETriggerEvent::Completed, &ASLPlayerCharacter::BlockReleased);
	// Odak kaybında girdi "Canceled" biter: sağ tık basılı kalmış sayılmasın (saldırılar skill olurdu)
	Bind(BlockAction, ETriggerEvent::Canceled, &ASLPlayerCharacter::BlockReleased);
}

void ASLPlayerCharacter::Move(const FInputActionValue& Value)
{
	// Savuşturuldu ya da yere düştü: kısa bir süre kontrol yok (cezanın kendisi bu)
	FGameplayTagContainer NoMoveTags;
	NoMoveTags.AddTag(SLGameplayTags::State_Staggered);
	NoMoveTags.AddTag(SLGameplayTags::State_Down);
	if (GetAbilitySystemComponent()->HasAnyMatchingGameplayTags(NoMoveTags)) return;

	// Kılıç vurduktan sonra yön tuşu saldırıyı bırakır (toparlanmayı beklemeden koş).
	// Kombo sürüyorsa (tık beklenmiş) ya da tıklamaya süre tanınmadıysa saldırı kendisi izin vermez.
	if (Value.Get<FVector2D>().SizeSquared() > MoveCancelThreshold * MoveCancelThreshold)
	{
		CancelActiveAttack();
	}

	FVector2D AxisValue = Value.Get<FVector2D>();
	FRotator YawRotation(0.f, GetControlRotation().Yaw,0.f);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	
	AddMovementInput(Forward, AxisValue.Y);
	AddMovementInput(Right, AxisValue.X);
}

void ASLPlayerCharacter::Look(const FInputActionValue& Value)
{
	// Kilitliyken kamerayı lock-on component yönetir
	if (IsStrafing()) return;

	FVector2D AxisValue = Value.Get<FVector2D>();
	AddControllerYawInput(AxisValue.X);
	AddControllerPitchInput(AxisValue.Y);
}

void ASLPlayerCharacter::LockOn(const FInputActionValue& Value)
{
	LockComponent->ToggleLockOn();
}

void ASLPlayerCharacter::LightAttack(const FInputActionValue& Value)
{
	// PBZ akoru: sağ tık basılıyken sol tık = skill 2
	if (ResolveAttackInput(ESLAttackButton::Light, bBlockHeld) == ESLAttackInput::Skill2)
	{
		UseSkill(1);
		return;
	}

	// Zincirin son vuruşundan sonraki tık: kapanış hamlesi (özel hamle ya da ağır vuruş)
	if (const TSubclassOf<UGameplayAbility> Closer = PickChainCloser())
	{
		TryActivateOrBuffer(Closer, ChainCloserBufferDuration);
		return;
	}

	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		this, SLGameplayTags::Event_Input_LightAttack, FGameplayEventData());

	// Kapanış vuruşu sürerken basılan tık yeni zinciri başlatır: kılıç çekilene kadar beklesin, kaybolmasın
	// (Hafif zincir sürerken değil: orada tık zinciri ilerletir, tampona gerek yok)
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	const bool bClosing = !SLAbilityQuery::IsActive(ASC, LightAttackAbility)
		&& ASC->HasMatchingGameplayTag(SLGameplayTags::State_Attacking);
	// Kaçışın ardından atılma saldırısı; hedef uzaktaysa takla atarak gelen atılma kesiği; yoksa hafif zincir
	const bool bLeap = !IsInDashAttackWindow() && WantsLeapSlash();
	const TSubclassOf<UGameplayAbility> Attack = IsInDashAttackWindow() ? DashAttackAbility
		: (bLeap ? LeapSlashAbility : LightAttackAbility);
	TryActivateOrBuffer(Attack, bClosing ? ChainCloserBufferDuration : -1.f);
}

TSubclassOf<UGameplayAbility> ASLPlayerCharacter::PickChainCloser() const
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	const FGameplayAbilitySpec* Spec = SLAbilityQuery::FindActiveSpec(ASC, LightAttackAbility);
	const USLMeleeAttackAbility* Light = Spec ? Cast<USLMeleeAttackAbility>(Spec->GetPrimaryInstance()) : nullptr;
	if (!Light || !Light->IsOnLastStep()) return nullptr;

	// Focus yetiyorsa sıradaki özel hamle, yetmiyorsa ağır vuruş
	if (!ComboSkills.IsEmpty())
	{
		const TSubclassOf<UGameplayAbility> Skill = ComboSkills[NextComboSkill % ComboSkills.Num()];
		const USLSkillAbility* SkillCDO = Skill ? Cast<USLSkillAbility>(Skill->GetDefaultObject()) : nullptr;
		const float Focus = ASC->GetNumericAttribute(USLAttributeSet::GetFocusAttribute());
		if (SkillCDO && Focus >= SkillCDO->GetFocusCost()) return Skill;
	}
	return HeavyAttackAbility;
}

ESLAttackInput ASLPlayerCharacter::ResolveAttackInput(ESLAttackButton Button, bool bBlockHeld)
{
	if (Button == ESLAttackButton::Heavy) return bBlockHeld ? ESLAttackInput::Skill1 : ESLAttackInput::Heavy;
	return bBlockHeld ? ESLAttackInput::Skill2 : ESLAttackInput::Light;
}

void ASLPlayerCharacter::HeavyAttack(const FInputActionValue& Value)
{
	if (ResolveAttackInput(ESLAttackButton::Heavy, bBlockHeld) == ESLAttackInput::Skill1)
	{
		UseSkill(0);
		return;
	}

	// F F F: pencere içindeki 3. F, Focus (Sha Chi) yetiyorsa zincir skili; Focus'u skill kendisi harcar
	const float Now = GetWorld()->GetTimeSeconds();
	HeavyPresses = NextHeavyPress(HeavyPresses, Now - LastHeavyPressTime, HeavyChainWindow);
	LastHeavyPressTime = Now;
	if (const USLSkillAbility* SkillCDO = HeavyChainSkill ? Cast<USLSkillAbility>(HeavyChainSkill->GetDefaultObject()) : nullptr)
	{
		const float Focus = GetAbilitySystemComponent()->GetNumericAttribute(USLAttributeSet::GetFocusAttribute());
		if (HeavyPressFiresSkill(HeavyPresses, Focus, SkillCDO->GetFocusCost()))
		{
			HeavyPresses = 0;
			TryActivateOrBuffer(HeavyChainSkill, ChainCloserBufferDuration);
			return;
		}
	}
	TryActivateOrBuffer(HeavyAttackAbility);
}

void ASLPlayerCharacter::UseSkill(int32 SkillIndex)
{
	const TSubclassOf<UGameplayAbility> Skill = ComboSkills.IsValidIndex(SkillIndex) ? ComboSkills[SkillIndex] : nullptr;
	if (!Skill) return;

	// Blok tutuluyken skill: önce blok biter (skill bloklarken başlayamaz). Skill başlamazsa blok kendiliğinden
	// geri gelmez: yeniden başlatmak parry penceresini bedavaya tazelerdi (sağ tığa yeniden basmak gerekir).
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	SLAbilityQuery::CancelActive(ASC, BlockAbility);
	ASC->TryActivateAbilityByClass(Skill);
}

bool ASLPlayerCharacter::TryActivate(TSubclassOf<UGameplayAbility> Ability)
{
	if (!Ability || !GetAbilitySystemComponent()->TryActivateAbilityByClass(Ability)) return false;

	// Gerçekten başladıysa say: tampondan düşen basış bekleme süresini ve skill sırasını harcamaz
	if (Ability == LeapSlashAbility) LastLeapSlashTime = GetWorld()->GetTimeSeconds();
	if (!ComboSkills.IsEmpty() && Ability == ComboSkills[NextComboSkill % ComboSkills.Num()]) ++NextComboSkill;
	return true;
}

void ASLPlayerCharacter::TryActivateOrBuffer(TSubclassOf<UGameplayAbility> Ability, float BufferDuration)
{
	if (!Ability) return;
	if (TryActivate(Ability))
	{
		BufferedAbility = nullptr;
		return;
	}

	BufferedAbility = Ability;
	BufferedTime = GetWorld()->GetTimeSeconds();
	BufferedDuration = BufferDuration >= 0.f ? BufferDuration : InputBufferDuration;
}

AActor* ASLPlayerCharacter::FindMeleeTarget(float Range, float MaxAngleDegrees) const
{
	// Kilitliyse niyet belli: kilitli hedef (menzilin biraz dışında da olsa).
	// Kilitliyken yön tuşu yana kaymak içindir, vuruşu başka yöne çevirmez (yoksa vuruşlar sağa sola savrulur).
	if (const ASLCharacterBase* Locked = Cast<ASLCharacterBase>(LockComponent->GetTarget()))
	{
		if (!Locked->IsDead() && FVector::Dist2D(Locked->GetActorLocation(), GetActorLocation()) <= Range * 1.5f)
		{
			return const_cast<ASLCharacterBase*>(Locked);
		}
	}

	// Kilit yoksa: oyuncunun hareket yönü, yön tuşuna basmıyorsa kameranın baktığı yön.
	// (Karakterin kendi yönü kullanılırsa, yandaki düşmana dönmek için önce yürümek gerekir.)
	const FVector InputDir = GetLastMovementInputVector().GetSafeNormal2D();
	const FVector Desired = InputDir.IsNearlyZero()
		? FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector()
		: InputDir;
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(MaxAngleDegrees));

	AActor* Best = nullptr;
	float BestScore = -TNumericLimits<float>::Max();
	for (TActorIterator<ASLEnemyCharacter> It(GetWorld()); It; ++It)
	{
		ASLEnemyCharacter* Enemy = *It;
		if (Enemy->IsDead()) continue;

		FVector ToEnemy = Enemy->GetActorLocation() - GetActorLocation();
		ToEnemy.Z = 0.f;
		const float Dist = ToEnemy.Size();
		if (Dist > Range) continue;

		const float Dot = FVector::DotProduct(Desired, ToEnemy.GetSafeNormal());
		if (Dot < MinDot) continue;

		// Yöne uygunluk mesafeden daha önemli
		const float Score = Dot * 2.f - Dist / Range;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Enemy;
		}
	}
	return Best;
}

int32 ASLPlayerCharacter::NextHeavyPress(int32 PreviousPresses, float SecondsSinceLastPress, float ChainWindow)
{
	return SecondsSinceLastPress <= ChainWindow ? PreviousPresses + 1 : 1;
}

bool ASLPlayerCharacter::HeavyPressFiresSkill(int32 PressIndex, float Focus, float SkillCost)
{
	return PressIndex >= 3 && Focus >= SkillCost;
}

bool ASLPlayerCharacter::ShouldLeapSlash(float Distance, float MinRange, float MaxRange, bool bAttacking,
	float TimeSinceLast, float Cooldown)
{
	return !bAttacking && TimeSinceLast >= Cooldown && Distance >= MinRange && Distance <= MaxRange;
}

bool ASLPlayerCharacter::WantsLeapSlash() const
{
	if (!LeapSlashAbility) return false;
	const bool bAttacking = GetAbilitySystemComponent()->HasMatchingGameplayTag(SLGameplayTags::State_Attacking);
	const AActor* Target = bAttacking ? nullptr : FindMeleeTarget(LeapSlashMaxRange, LeapSlashMaxAngle);
	// Toparlanıp uzakta bekleyen bossa atılmaz: saldırısını görmek için mesafe korunur
	const ASLEnemyCharacter* Enemy = Cast<ASLEnemyCharacter>(Target);
	if (Enemy && Enemy->IsKeepingDistance()) return false;
	const float Distance = Target ? FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) : -1.f;
	return ShouldLeapSlash(Distance, LeapSlashMinRange, LeapSlashMaxRange, bAttacking,
		GetWorld()->GetTimeSeconds() - LastLeapSlashTime, LeapSlashCooldown);
}
