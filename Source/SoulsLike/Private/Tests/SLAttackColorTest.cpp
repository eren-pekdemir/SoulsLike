// Saldırı rengi: yalnızca son vuruş mavi/kırmızı; renk parry, gard kırılması ve parlamayı belirler.

#include "Abilities/SLAirSlamAbility.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimMontage.h"
#include "Characters/SLEnemyCharacter.h"
#include "Misc/AutomationTest.h"
#include "HAL/IConsoleManager.h"
#include "Characters/SLPlayerCharacter.h"
#include "Combat/SLSlashProjectile.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Abilities/SLAttributeSet.h"
#include "Combat/SLCombatFeelSettings.h"
#include "SLGameplayTags.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLAttackColorTestHelpers
{
	constexpr EAutomationTestFlags ColorTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	ASLEnemyCharacter* SpawnColorBoss(UWorld* World, const FVector& Location = FVector(0, 0, 100),
		const FRotator& Rotation = FRotator::ZeroRotator)
	{
		UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
			TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASLEnemyCharacter* Boss = BossClass ? World->SpawnActor<ASLEnemyCharacter>(BossClass, Location, Rotation, Params) : nullptr;
		if (Boss) UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss)->InitAbilityActorInfo(Boss, Boss);
		return Boss;
	}

	bool SetColorTestStep(UObject* Ability, UAnimMontage* Montage)
	{
		FArrayProperty* Prop = Ability ? FindFProperty<FArrayProperty>(Ability->GetClass(), TEXT("Steps")) : nullptr;
		if (!Prop) return false;
		TArray<FSLAttackStep>& Steps = *Prop->ContainerPtrToValuePtr<TArray<FSLAttackStep>>(Ability);
		FSLAttackStep Step;
		Step.Montage = Montage;
		Steps = { Step };
		return true;
	}

	// Oyuncu +X'e bakar (orijin), boss önünde (+X) ona bakar
	struct FColorDuel
	{
		ASLCharacterBase* Player = nullptr;
		ASLEnemyCharacter* Boss = nullptr;
		UAbilitySystemComponent* PlayerASC = nullptr;
		UAbilitySystemComponent* BossASC = nullptr;
	};

	bool SpawnColorDuel(UWorld* World, FColorDuel& Out)
	{
		UClass* PlayerClass = LoadClass<ASLCharacterBase>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Out.Player = PlayerClass ? World->SpawnActor<ASLCharacterBase>(PlayerClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
		Out.Boss = SpawnColorBoss(World, FVector(200, 0, 100), FRotator(0, 180, 0));
		if (!Out.Player || !Out.Boss) return false;
		Out.PlayerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Out.Player);
		Out.PlayerASC->InitAbilityActorInfo(Out.Player, Out.Player);
		Out.BossASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Out.Boss);
		for (UAbilitySystemComponent* ASC : { Out.PlayerASC, Out.BossASC })
		{
			for (const FGameplayAttribute& Attribute : { USLAttributeSet::GetMaxFocusAttribute(), USLAttributeSet::GetFocusAttribute(),
				USLAttributeSet::GetMaxStaminaAttribute(), USLAttributeSet::GetStaminaAttribute(),
				USLAttributeSet::GetMaxGuardAttribute(), USLAttributeSet::GetGuardAttribute() })
			{
				ASC->SetNumericAttributeBase(Attribute, 100.f);
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorLastHit, "SoulsLike.Combat.Color.HitColorOnlyLastHit",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorLastHit::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("son adımın son vuruşu renkli"), USLMeleeAttackAbility::HitColor(ESLAttackColor::Blue, true, 2, 3) == ESLAttackColor::Blue);
	TestTrue(TEXT("ilk vuruş renksiz"), USLMeleeAttackAbility::HitColor(ESLAttackColor::Blue, true, 0, 3) == ESLAttackColor::None);
	TestTrue(TEXT("son adım değilse renksiz"), USLMeleeAttackAbility::HitColor(ESLAttackColor::Blue, false, 2, 3) == ESLAttackColor::None);
	TestTrue(TEXT("kırmızı son vuruş"), USLMeleeAttackAbility::HitColor(ESLAttackColor::Red, true, 1, 2) == ESLAttackColor::Red);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorSingleWindow, "SoulsLike.Combat.Color.HitColorSingleWindow",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorSingleWindow::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("tek pencere renkli"), USLMeleeAttackAbility::HitColor(ESLAttackColor::Red, true, 0, 1) == ESLAttackColor::Red);
	TestTrue(TEXT("pencere sayılamadıysa da renkli"), USLMeleeAttackAbility::HitColor(ESLAttackColor::Red, true, 0, 0) == ESLAttackColor::Red);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorOverride, "SoulsLike.Combat.Color.EffectiveUsesOverride",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorOverride::RunTest(const FString& Parameters)
{
	USLMeleeAttackAbility* Ability = NewObject<USLMeleeAttackAbility>();
	TestTrue(TEXT("varsayılan renksiz"), Ability->GetEffectiveColor() == ESLAttackColor::None);
	Ability->SetColorOverride(ESLAttackColor::Red);
	TestTrue(TEXT("dizi rengi geçerli"), Ability->GetEffectiveColor() == ESLAttackColor::Red);
	Ability->ClearColorOverride();
	TestTrue(TEXT("temizlenince kendi rengi"), Ability->GetEffectiveColor() == Ability->AttackColor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorOverrideClearedOnEnd, "SoulsLike.Combat.Color.ColorOverrideClearedOnEnd",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorOverrideClearedOnEnd::RunTest(const FString& Parameters)
{
	UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_AirSlam.AM_Boss_AirSlam"));
	if (!TestNotNull(TEXT("montaj"), Montage)) return false;

	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SLAttackColorTestHelpers::SpawnColorBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	Boss->GetMesh()->InitAnim(true);
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);

	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLAirSlamAbility::StaticClass()));
	const FGameplayAbilitySpec* Given = ASC->FindAbilitySpecFromHandle(Handle);
	USLMeleeAttackAbility* Instance = Given ? Cast<USLMeleeAttackAbility>(Given->GetPrimaryInstance()) : nullptr;
	if (!TestTrue(TEXT("adım"), Instance && SLAttackColorTestHelpers::SetColorTestStep(Instance, Montage))) return false;

	Instance->SetColorOverride(ESLAttackColor::Blue);
	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));
	TestTrue(TEXT("çalışırken dizi rengi"), Instance->GetEffectiveColor() == ESLAttackColor::Blue);
	ASC->CancelAbilityHandle(Handle);
	TestTrue(TEXT("bitince dizi rengi sızmaz"), Instance->GetEffectiveColor() == Instance->AttackColor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorRedBlockStaggersBoss, "SoulsLike.Combat.Color.RedBlockStaggersBoss",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorRedBlockStaggersBoss::RunTest(const FString& Parameters)
{
	// Kırmızıyı bloklamak ödüllendirir: oyuncu tutar, boss bir süre sendeler (vurma fırsatı)
	FSLTestWorld World;
	SLAttackColorTestHelpers::FColorDuel Duel;
	if (!TestTrue(TEXT("düello"), SLAttackColorTestHelpers::SpawnColorDuel(World.Get(), Duel))) return false;
	Duel.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_Blocking, 1);
	TestTrue(TEXT("kırmızı bloklanır"), Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Light, false, ESLAttackColor::Red) == ESLHitResult::Blocked);
	TestFalse(TEXT("oyuncu sendelemez"), Duel.PlayerASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));
	World.Advance(1.4f, 0.1f);
	TestTrue(TEXT("boss hâlâ sendeliyor"), Duel.BossASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorRedNotParryable, "SoulsLike.Combat.Color.RedNotParryable",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorRedNotParryable::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	SLAttackColorTestHelpers::FColorDuel Duel;
	if (!TestTrue(TEXT("düello"), SLAttackColorTestHelpers::SpawnColorDuel(World.Get(), Duel))) return false;
	Duel.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_Parrying, 1);
	TestTrue(TEXT("kırmızı parry'lenmez"), Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Light, false, ESLAttackColor::Red) == ESLHitResult::Hit);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorBlueParryStaggers, "SoulsLike.Combat.Color.BlueParryStaggersBoss",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorBlueParryStaggers::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	SLAttackColorTestHelpers::FColorDuel Duel;
	if (!TestTrue(TEXT("düello"), SLAttackColorTestHelpers::SpawnColorDuel(World.Get(), Duel))) return false;
	Duel.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_Parrying, 1);
	// Ağır olsa bile mavi parry'lenir: rengi tür değil renk belirler
	TestTrue(TEXT("mavi parry'lenir"), Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Heavy, false, ESLAttackColor::Blue) == ESLHitResult::Parried);
	TestTrue(TEXT("boss hemen sendeler"), Duel.BossASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));
	// Kısa ceza sendelemesi; mavi parry Sha Chi'yi düz parry'den çok eritir (2026-12-07)
	TestEqual(TEXT("gard erir"), Duel.BossASC->GetNumericAttribute(USLAttributeSet::GetGuardAttribute()),
		100.f - GetDefault<USLCombatFeelSettings>()->BlueParryGuardDamage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorPlainParryDrains, "SoulsLike.Combat.Color.PlainParryDrainsGuard",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorPlainParryDrains::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	SLAttackColorTestHelpers::FColorDuel Duel;
	if (!TestTrue(TEXT("düello"), SLAttackColorTestHelpers::SpawnColorDuel(World.Get(), Duel))) return false;
	Duel.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_Parrying, 1);
	TestTrue(TEXT("renksiz parry'lenir"), Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Light, false, ESLAttackColor::None) == ESLHitResult::Parried);
	TestFalse(TEXT("boss sendelemez"), Duel.BossASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));
	TestEqual(TEXT("gard erir"), Duel.BossASC->GetNumericAttribute(USLAttributeSet::GetGuardAttribute()),
		100.f - GetDefault<USLCombatFeelSettings>()->ParryGuardDamage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorPlainHeavyNoParry, "SoulsLike.Combat.Color.PlainHeavyParryable",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorPlainHeavyNoParry::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	SLAttackColorTestHelpers::FColorDuel Duel;
	if (!TestTrue(TEXT("düello"), SLAttackColorTestHelpers::SpawnColorDuel(World.Get(), Duel))) return false;
	Duel.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_Parrying, 1);
	Duel.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_Blocking, 1);
	// Yalnızca kırmızı savuşturulamaz: renksiz ağır vuruş da zamanlı parry'ye düşer
	TestTrue(TEXT("renksiz ağır savuşturulur"), Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Heavy, false, ESLAttackColor::None) == ESLHitResult::Parried);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorPlayerBlockHolds, "SoulsLike.Combat.Color.PlayerBlockNeverBreaks",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorPlayerBlockHolds::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	SLAttackColorTestHelpers::FColorDuel Duel;
	if (!TestTrue(TEXT("düello"), SLAttackColorTestHelpers::SpawnColorDuel(World.Get(), Duel))) return false;
	Duel.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_Blocking, 1);
	Duel.PlayerASC->SetNumericAttributeBase(USLAttributeSet::GetFocusAttribute(), 0.f);
	Duel.PlayerASC->SetNumericAttributeBase(USLAttributeSet::GetStaminaAttribute(), 0.f);
	for (int32 i = 0; i < 3; ++i)
	{
		TestTrue(TEXT("kaynak bitse de blok tutar"), Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Heavy, false, ESLAttackColor::None) == ESLHitResult::Blocked);
	}
	TestFalse(TEXT("oyuncu sendelemez"), Duel.PlayerASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorPlainNoGlint, "SoulsLike.Combat.Color.PlainHasNoGlint",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorPlainNoGlint::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Settings = GetDefault<USLCombatFeelSettings>();
	TestFalse(TEXT("renksiz parlamaz"), USLCombatComponent::ShowsGlint(ESLAttackColor::None));
	TestTrue(TEXT("mavi parlar"), USLCombatComponent::ShowsGlint(ESLAttackColor::Blue));
	TestTrue(TEXT("kırmızı parlar"), USLCombatComponent::ShowsGlint(ESLAttackColor::Red));
	TestTrue(TEXT("mavi rengi"), USLCombatComponent::GlintColorFor(ESLAttackColor::Blue) == Settings->GlintParryableColor);
	TestTrue(TEXT("kırmızı rengi"), USLCombatComponent::GlintColorFor(ESLAttackColor::Red) == Settings->GlintUnparryableColor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorFlashSlows, "SoulsLike.Combat.Color.FlashMomentSlowsTime",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorFlashSlows::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(World.Get());
	if (!TestNotNull(TEXT("an sistemi"), Moments)) return false;
	Moments->PlayAttackFlashMoment();
	World.Advance(0.05f);
	TestEqual(TEXT("ağır çekim"), UGameplayStatics::GetGlobalTimeDilation(World.Get()),
		GetDefault<USLCombatFeelSettings>()->AttackFlashSlowMoDilation, 0.01f);
	World.Advance(0.5f);
	TestEqual(TEXT("normale döner"), UGameplayStatics::GetGlobalTimeDilation(World.Get()), 1.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorFlashRestores, "SoulsLike.Combat.Color.FlashMomentRestoresTime",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorFlashRestores::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(World.Get());
	if (!TestNotNull(TEXT("an sistemi"), Moments)) return false;
	// Üst üste iki an: zaman yavaş kalmamalı
	Moments->PlayAttackFlashMoment();
	World.Advance(0.05f);
	Moments->PlayAttackFlashMoment();
	World.Advance(1.f);
	TestEqual(TEXT("normale döner"), UGameplayStatics::GetGlobalTimeDilation(World.Get()), 1.f, 0.01f);
	return true;
}

namespace SLAttackColorTestHelpers
{
	// Boss'a havadan inişi verip başlatır (renk dizi ezmesiyle)
	USLMeleeAttackAbility* StartColorSlam(FAutomationTestBase& Test, ASLEnemyCharacter* Boss, ESLAttackColor Color)
	{
		UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_AirSlam.AM_Boss_AirSlam"));
		UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
		Boss->GetMesh()->InitAnim(true);
		// Gerçek yetenek (Ability.Attack etiketi BP'de)
		UClass* SlamClass = LoadClass<USLAirSlamAbility>(nullptr, TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_AirSlam.GA_Boss_AirSlam_C"));
		if (!SlamClass) return nullptr;
		FGameplayAbilitySpecHandle Handle;
		if (const FGameplayAbilitySpec* Existing = ASC->FindAbilitySpecFromClass(SlamClass)) Handle = Existing->Handle;
		else Handle = ASC->GiveAbility(FGameplayAbilitySpec(SlamClass));
		const FGameplayAbilitySpec* Given = ASC->FindAbilitySpecFromHandle(Handle);
		USLMeleeAttackAbility* Instance = Given ? Cast<USLMeleeAttackAbility>(Given->GetPrimaryInstance()) : nullptr;
		if (!Montage || !Instance) return nullptr;
		Instance->SetColorOverride(Color);
		return ASC->TryActivateAbility(Handle) ? Instance : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorRedEvadeCounters, "SoulsLike.Combat.Color.RedEvadeEarnsSlash",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorRedEvadeCounters::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SLAttackColorTestHelpers::SpawnColorBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	TestFalse(TEXT("saldırmıyorsa yok"), ASLPlayerCharacter::EarnsEvadeSlash(Boss));
	TestFalse(TEXT("saldıran yoksa yok"), ASLPlayerCharacter::EarnsEvadeSlash(nullptr));
	if (!TestNotNull(TEXT("kırmızı iniş"), SLAttackColorTestHelpers::StartColorSlam(*this, Boss, ESLAttackColor::Red))) return false;
	TestTrue(TEXT("kırmızıdan kaçış kesik kazandırır"), ASLPlayerCharacter::EarnsEvadeSlash(Boss));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorPlainEvadeNoSlash, "SoulsLike.Combat.Color.PlainEvadeNoSlash",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorPlainEvadeNoSlash::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SLAttackColorTestHelpers::SpawnColorBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	if (!TestNotNull(TEXT("mavi iniş"), SLAttackColorTestHelpers::StartColorSlam(*this, Boss, ESLAttackColor::Blue))) return false;
	TestFalse(TEXT("maviden kaçış kesik vermez"), ASLPlayerCharacter::EarnsEvadeSlash(Boss));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorSlashInterrupts, "SoulsLike.Combat.Color.SlashInterruptsTarget",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorSlashInterrupts::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SLAttackColorTestHelpers::SpawnColorBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	USLMeleeAttackAbility* Slam = SLAttackColorTestHelpers::StartColorSlam(*this, Boss, ESLAttackColor::Red);
	if (!TestNotNull(TEXT("iniş"), Slam)) return false;

	// Test dünyasında çakışma olayı gelmez: kesiğin değme anındaki tepkisi doğrudan denenir
	TestTrue(TEXT("iniş sürüyor"), Slam->IsActive());
	ASLSlashProjectile::InterruptVictim(Boss);
	TestFalse(TEXT("kesik değince saldırı kesilir"), Slam->IsActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLTraceDebugCVar, "SoulsLike.Combat.Trace.DebugCVarToggles",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLTraceDebugCVar::RunTest(const FString& Parameters)
{
	IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("sl.DebugWeaponTrace"));
	if (!TestNotNull(TEXT("konsol değişkeni"), CVar)) return false;
	TestFalse(TEXT("varsayılan kapalı"), USLCombatComponent::IsTraceDebugOn());
	CVar->Set(1, ECVF_SetByCode);
	TestTrue(TEXT("açılır"), USLCombatComponent::IsTraceDebugOn());
	CVar->Set(0, ECVF_SetByCode);
	TestFalse(TEXT("kapanır"), USLCombatComponent::IsTraceDebugOn());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorNoLiveRecolor, "SoulsLike.Combat.Color.RunningAttackKeepsColor",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorNoLiveRecolor::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SLAttackColorTestHelpers::SpawnColorBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	USLMeleeAttackAbility* Slam = SLAttackColorTestHelpers::StartColorSlam(*this, Boss, ESLAttackColor::Red);
	if (!TestNotNull(TEXT("kırmızı iniş"), Slam)) return false;
	// Aynı yetenekli sonraki halka başlayamazken rengini süren saldırıya yazamaz
	Slam->SetColorOverride(ESLAttackColor::Blue);
	TestTrue(TEXT("süren saldırı kırmızı kalır"), Slam->GetEffectiveColor() == ESLAttackColor::Red);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorSlashNoExtraReact, "SoulsLike.Combat.Color.SlashLeavesReactToDamage",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorSlashNoExtraReact::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SLAttackColorTestHelpers::SpawnColorBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	int32 Reacts = 0;
	ASC->GenericGameplayEventCallbacks.FindOrAdd(SLGameplayTags::Event_HitReact).AddLambda(
		[&Reacts](const FGameplayEventData*) { ++Reacts; });
	// Tepkiye hasar yolu karar verir (sendeleme, yerde, zırh, ölüm); kesik ayrıca tepki göndermez
	ASLSlashProjectile::InterruptVictim(Boss);
	TestEqual(TEXT("ek darbe tepkisi yok"), Reacts, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLColorRedBlockedNoFinisher, "SoulsLike.Combat.Color.RedOnBlockerIsNotLethal",
	SLAttackColorTestHelpers::ColorTestFlags)
bool FSLColorRedBlockedNoFinisher::RunTest(const FString& Parameters)
{
	// Bloklayana kırmızı: gard kırılır, hasar yok; öldürücü bitiriciye dönmemeli
	TestTrue(TEXT("kırmızı bloklayana öldürmez"), USLMeleeAttackAbility::IsBlockedForLethal(false, true));
	TestFalse(TEXT("bloklanamaz öldürebilir"), USLMeleeAttackAbility::IsBlockedForLethal(true, true));
	TestFalse(TEXT("blok yoksa öldürebilir"), USLMeleeAttackAbility::IsBlockedForLethal(false, false));
	return true;
}

#endif
