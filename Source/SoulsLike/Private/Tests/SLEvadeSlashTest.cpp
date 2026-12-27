// Kırmızıdan kaçış: yerinde havalan, havadan kesik, düşmana dal, tek büyük vuruş, kontrol oyuncuda.

#include "Abilities/SLAirSlamAbility.h"
#include "Abilities/SLEvadeSlashAbility.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/SLAttributeSet.h"
#include "Misc/AutomationTest.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "SLGameplayTags.h"
#include "SLTestWorld.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLSlashProjectile.h"
#include "EngineUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLEvadeSlashTestHelpers
{
	constexpr EAutomationTestFlags EvadeSlashTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const TCHAR* EvadeSlashPath = TEXT("/Game/SoulsLike/GAS/Ability/GA_Player_EvadeSlash.GA_Player_EvadeSlash_C");
	const TCHAR* EvadeCounterPath = TEXT("/Game/SoulsLike/GAS/Ability/GA_Player_EvadeCounter.GA_Player_EvadeCounter_C");

	struct FEvadeDuel
	{
		ASLPlayerCharacter* Player = nullptr;
		ASLEnemyCharacter* Boss = nullptr;
		UAbilitySystemComponent* PlayerASC = nullptr;
		UAbilitySystemComponent* BossASC = nullptr;
	};

	// Oyuncu orijinde +X'e bakar, boss 250 cm önünde ona bakar
	bool SpawnEvadeDuel(UWorld* World, FEvadeDuel& Out)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
		UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
		Out.Player = PlayerClass ? World->SpawnActor<ASLPlayerCharacter>(PlayerClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
		Out.Boss = BossClass ? World->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(250, 0, 100), FRotator(0, 180, 0), Params) : nullptr;
		if (!Out.Player || !Out.Boss) return false;
		Out.PlayerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Out.Player);
		Out.BossASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Out.Boss);
		Out.PlayerASC->InitAbilityActorInfo(Out.Player, Out.Player);
		Out.BossASC->InitAbilityActorInfo(Out.Boss, Out.Boss);
		Out.Player->GetMesh()->InitAnim(true);
		Out.Boss->GetMesh()->InitAnim(true);
		// Test dünyası başlangıç yeteneklerini vermez: kırmızıdan kaçışın cevabını elle ver
		if (UClass* CounterClass = LoadClass<UGameplayAbility>(nullptr, EvadeCounterPath))
		{
			if (!Out.PlayerASC->FindAbilitySpecFromClass(CounterClass)) Out.PlayerASC->GiveAbility(FGameplayAbilitySpec(CounterClass));
		}
		return true;
	}

	// Boss kırmızı havadan inişte (oyuncu bundan kaçacak)
	bool StartRedSlamForEvade(UAbilitySystemComponent* BossASC)
	{
		UClass* SlamClass = LoadClass<USLAirSlamAbility>(nullptr, TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_AirSlam.GA_Boss_AirSlam_C"));
		if (!SlamClass) return false;
		const FGameplayAbilitySpec* Spec = BossASC->FindAbilitySpecFromClass(SlamClass);
		const FGameplayAbilitySpecHandle Handle = Spec ? Spec->Handle : BossASC->GiveAbility(FGameplayAbilitySpec(SlamClass));
		USLMeleeAttackAbility* Instance = Cast<USLMeleeAttackAbility>(BossASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
		if (!Instance) return false;
		Instance->SetColorOverride(ESLAttackColor::Red);
		return BossASC->TryActivateAbility(Handle);
	}

	USLEvadeSlashAbility* FindActiveEvadeSlash(UAbilitySystemComponent* ASC)
	{
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.IsActive() && Spec.Ability && Spec.Ability->IsA<USLEvadeSlashAbility>())
			{
				return Cast<USLEvadeSlashAbility>(Spec.GetPrimaryInstance());
			}
		}
		return nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeSlashLaunchSpeed, "SoulsLike.Combat.EvadeSlash.LaunchSpeedReachesHeight",
	SLEvadeSlashTestHelpers::EvadeSlashTestFlags)
bool FSLEvadeSlashLaunchSpeed::RunTest(const FString& Parameters)
{
	// v = sqrt(2 g h): 980 cm/s² ile 200 cm yükseklik
	TestEqual(TEXT("200 cm için kalkış hızı"), USLEvadeSlashAbility::LaunchSpeed(200.f, 980.f), FMath::Sqrt(2.f * 980.f * 200.f), 0.01f);
	TestEqual(TEXT("yükseklik yoksa sıçramaz"), USLEvadeSlashAbility::LaunchSpeed(0.f, 980.f), 0.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeCounterFacesAttacker, "SoulsLike.Combat.EvadeSlash.RedEvadeCountersFacingAttacker",
	SLEvadeSlashTestHelpers::EvadeSlashTestFlags)
bool FSLEvadeCounterFacesAttacker::RunTest(const FString& Parameters)
{
	using namespace SLEvadeSlashTestHelpers;
	FSLTestWorld World;
	FEvadeDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnEvadeDuel(World.Get(), Duel))) return false;
	if (!TestTrue(TEXT("kırmızı iniş başladı"), StartRedSlamForEvade(Duel.BossASC))) return false;

	// Oyuncu yana bakarken kaçsın: karşı saldırı saldırana dönerek başlamalı
	Duel.Player->SetActorRotation(FRotator(0, 90, 0));
	const FVector Before = Duel.Player->GetActorLocation();
	Duel.Player->OnAttackEvaded(Duel.Boss);

	TestTrue(TEXT("arkasına ışınlanmadı"), FVector::Dist2D(Duel.Player->GetActorLocation(), Before) < 1.f);
	TestTrue(TEXT("saldırana döndü"), FMath::Abs(FRotator::NormalizeAxis(Duel.Player->GetActorRotation().Yaw)) < 1.f);

	UClass* CounterClass = LoadClass<USLMeleeAttackAbility>(nullptr, EvadeCounterPath);
	if (!TestNotNull(TEXT("GA_Player_EvadeCounter"), CounterClass)) return false;
	const FGameplayAbilitySpec* Spec = Duel.PlayerASC->FindAbilitySpecFromClass(CounterClass);
	TestTrue(TEXT("karşı kesik başladı"), Spec && Spec->IsActive());
	TestNull(TEXT("eski havadan kesik başlamadı"), FindActiveEvadeSlash(Duel.PlayerASC));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeCounterFiresWaves, "SoulsLike.Combat.EvadeSlash.CounterFiresWaveOnLastSwingOnly",
	SLEvadeSlashTestHelpers::EvadeSlashTestFlags)
bool FSLEvadeCounterFiresWaves::RunTest(const FString& Parameters)
{
	using namespace SLEvadeSlashTestHelpers;
	FSLTestWorld World;
	FEvadeDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnEvadeDuel(World.Get(), Duel))) return false;
	if (!TestTrue(TEXT("kırmızı iniş başladı"), StartRedSlamForEvade(Duel.BossASC))) return false;
	Duel.Player->OnAttackEvaded(Duel.Boss);

	// Dalga yalnızca son kesikte (havadaki geri darbe) uçar; ilk iki kesik dalgasız
	USLCombatComponent* Combat = Duel.Player->FindComponentByClass<USLCombatComponent>();
	if (!TestNotNull(TEXT("savaş bileşeni"), Combat)) return false;
	auto CountWaves = [&World]()
	{
		int32 Count = 0;
		for (TActorIterator<ASLSlashProjectile> It(World.Get()); It; ++It) ++Count;
		return Count;
	};
	const int32 Before = CountWaves();
	Combat->OnWeaponTraceBegan.Broadcast();
	Combat->OnWeaponTraceBegan.Broadcast();
	TestEqual(TEXT("ilk iki kesikte dalga yok"), CountWaves() - Before, 0);
	Combat->OnWeaponTraceBegan.Broadcast();
	TestEqual(TEXT("son kesikte tek dalga"), CountWaves() - Before, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeSlashLandingHits, "SoulsLike.Combat.EvadeSlash.LandingHitsAndFrees",
	SLEvadeSlashTestHelpers::EvadeSlashTestFlags)
bool FSLEvadeSlashLandingHits::RunTest(const FString& Parameters)
{
	using namespace SLEvadeSlashTestHelpers;
	FSLTestWorld World;
	FEvadeDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnEvadeDuel(World.Get(), Duel))) return false;

	FGameplayEventData Payload;
	Payload.Instigator = Duel.Boss;
	UClass* SlashClass = LoadClass<USLEvadeSlashAbility>(nullptr, EvadeSlashPath);
	if (SlashClass && !Duel.PlayerASC->FindAbilitySpecFromClass(SlashClass)) Duel.PlayerASC->GiveAbility(FGameplayAbilitySpec(SlashClass));
	const FGameplayAbilitySpec* Spec = SlashClass ? Duel.PlayerASC->FindAbilitySpecFromClass(SlashClass) : nullptr;
	if (!TestNotNull(TEXT("yetenek verildi"), Spec)) return false;
	if (!TestTrue(TEXT("başladı"), Duel.PlayerASC->TriggerAbilityFromGameplayEvent(Spec->Handle,
		Duel.PlayerASC->AbilityActorInfo.Get(), SLGameplayTags::Event_EvadeSlash, &Payload, *Duel.PlayerASC))) return false;
	USLEvadeSlashAbility* Slash = FindActiveEvadeSlash(Duel.PlayerASC);
	if (!TestNotNull(TEXT("aktif"), Slash)) return false;

	const float HealthBefore = Duel.Boss->GetHealth();
	Slash->LandAndStrike();
	TestEqual(TEXT("iniş vuruşu tam hasar"), HealthBefore - Duel.Boss->GetHealth(), Slash->GetDiveDamage(), 0.5f);
	TestTrue(TEXT("büyük vuruş"), Slash->GetDiveDamage() >= 50.f);

	Slash->ReturnControl();
	TestNull(TEXT("sonra kontrol oyuncuda"), FindActiveEvadeSlash(Duel.PlayerASC));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeSlashContent, "SoulsLike.Combat.EvadeSlash.ContentReady",
	SLEvadeSlashTestHelpers::EvadeSlashTestFlags)
bool FSLEvadeSlashContent::RunTest(const FString& Parameters)
{
	using namespace SLEvadeSlashTestHelpers;
	UClass* SlashClass = LoadClass<USLEvadeSlashAbility>(nullptr, EvadeSlashPath);
	if (!TestNotNull(TEXT("GA_Player_EvadeSlash"), SlashClass)) return false;
	const USLEvadeSlashAbility* CDO = SlashClass->GetDefaultObject<USLEvadeSlashAbility>();
	TestTrue(TEXT("hava ve iniş montajı, kesik ve hasar ayarlı"), CDO->IsContentReady());

	const UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	const ASLPlayerCharacter* Player = PlayerClass ? PlayerClass->GetDefaultObject<ASLPlayerCharacter>() : nullptr;
	// Kırmızıdan kaçışın cevabı artık yerinde üç kesik (slash); eski havadan kesik oyuncuda değil
	UClass* CounterClass = LoadClass<USLMeleeAttackAbility>(nullptr, EvadeCounterPath);
	TestTrue(TEXT("karşı kesik oyuncuya verilmiş"), Player && CounterClass && Player->GetStartupAbilities().Contains(CounterClass));
	TestFalse(TEXT("havadan kesik oyuncudan çıkarıldı"), Player && Player->GetStartupAbilities().Contains(SlashClass));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLPerfectDodgeNoTeleport, "SoulsLike.Combat.EvadeSlash.PerfectDodgeDoesNotTeleport",
	SLEvadeSlashTestHelpers::EvadeSlashTestFlags)
bool FSLPerfectDodgeNoTeleport::RunTest(const FString& Parameters)
{
	using namespace SLEvadeSlashTestHelpers;
	FSLTestWorld World;
	FEvadeDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnEvadeDuel(World.Get(), Duel))) return false;

	// Kırmızı olmayan vuruştan son anda kaçış: düşmanın arkasına ışınlanma yok, atılma kendi yolunda sürer
	const FVector Before = Duel.Player->GetActorLocation();
	Duel.Player->OnAttackEvaded(Duel.Boss);
	TestTrue(FString::Printf(TEXT("ışınlanmadı (%.0f cm)"), FVector::Dist2D(Duel.Player->GetActorLocation(), Before)),
		FVector::Dist2D(Duel.Player->GetActorLocation(), Before) < 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRedNearMiss, "SoulsLike.Combat.EvadeSlash.RedDodgeCountsWithoutContact",
	SLEvadeSlashTestHelpers::EvadeSlashTestFlags)
bool FSLRedNearMiss::RunTest(const FString& Parameters)
{
	// Kırmızıdan kaçış kılıç değmese de sayılır: pencere boyunca kaçtıysa ve yakındaysa
	using F = USLMeleeAttackAbility;
	TestTrue(TEXT("yakında kaçtı, değmedi"), F::IsRedNearMiss(true, false, true, 250.f, 450.f));
	TestFalse(TEXT("kırmızı değil"), F::IsRedNearMiss(false, false, true, 250.f, 450.f));
	TestFalse(TEXT("vuruldu"), F::IsRedNearMiss(true, true, true, 250.f, 450.f));
	TestFalse(TEXT("kaçmadı"), F::IsRedNearMiss(true, false, false, 250.f, 450.f));
	TestFalse(TEXT("çok uzakta"), F::IsRedNearMiss(true, false, true, 900.f, 450.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRedEvadeTuning, "SoulsLike.Combat.EvadeSlash.RedEvadeRewardTuning",
	SLEvadeSlashTestHelpers::EvadeSlashTestFlags)
bool FSLRedEvadeTuning::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	TestTrue(TEXT("kaçış sonrası vurma süresi"), Feel->RedEvadeStaggerDuration >= 2.f);
	TestTrue(TEXT("kaçış Sha Chi eritir"), Feel->RedEvadeGuardDamage >= 60.f);
	TestTrue(TEXT("Sha Chi daha yavaş dolar"), Feel->ShaChiExhaustRefillTime >= 8.f);
	TestTrue(TEXT("oyuncu blokta daha çok geri kayar"), Feel->PlayerBlockPushScale >= 2.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeWaveVisual, "SoulsLike.Content.EvadeAnims.WaveHasVisual",
	SLEvadeSlashTestHelpers::EvadeSlashTestFlags)
bool FSLEvadeWaveVisual::RunTest(const FString& Parameters)
{
	// Kaçış dalgasının görseli BP'de serbestçe seçilir; yalnızca boş kalmasın
	UClass* WaveClass = LoadClass<ASLSlashProjectile>(nullptr, TEXT("/Game/SoulsLike/Combat/BP_EvadeSlashWave.BP_EvadeSlashWave_C"));
	if (!TestNotNull(TEXT("BP_EvadeSlashWave"), WaveClass)) return false;
	const ASLSlashProjectile* CDO = WaveClass->GetDefaultObject<ASLSlashProjectile>();
	TestFalse(TEXT("görsel seçili"), CDO->GetVisualPath().IsEmpty());
	TestFalse(TEXT("çarpma efekti seçili"), CDO->GetImpactPath().IsEmpty());
	return true;
}

#endif
