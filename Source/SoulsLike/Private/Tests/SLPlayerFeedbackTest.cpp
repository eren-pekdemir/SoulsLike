// Oyuncunun da düşman gibi kendi efekt teması (iz + vuruş efekti), sesi (saldırı/acı/ölüm) ve ağır vuruşta yer efekti var.

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLEffectTheme.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLVoiceSet.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLPlayerFeedbackTestHelpers
{
	constexpr EAutomationTestFlags PlayerFeedbackTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	const ASLPlayerCharacter* PlayerDefaults()
	{
		const UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
		return PlayerClass ? PlayerClass->GetDefaultObject<ASLPlayerCharacter>() : nullptr;
	}

	const ASLEnemyCharacter* BossDefaults()
	{
		const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
			TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
		return BossClass ? BossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLPlayerFeedbackTheme, "SoulsLike.Feedback.Player.OwnEffectTheme",
	SLPlayerFeedbackTestHelpers::PlayerFeedbackTestFlags)
bool FSLPlayerFeedbackTheme::RunTest(const FString& Parameters)
{
	using namespace SLPlayerFeedbackTestHelpers;
	const ASLPlayerCharacter* Player = PlayerDefaults();
	const ASLEnemyCharacter* Boss = BossDefaults();
	if (!TestNotNull(TEXT("oyuncu"), Player) || !TestNotNull(TEXT("boss"), Boss)) return false;
	const USLEffectTheme* Theme = Player->GetEffectTheme();
	if (!TestNotNull(TEXT("oyuncunun efekt teması"), Theme)) return false;
	TestTrue(TEXT("boss'unkinden farklı"), Theme != Boss->GetEffectTheme());
	TestFalse(TEXT("kılıç izi"), Theme->CascadeSwingTrail.IsNull() && Theme->SwingTrail.IsNull());
	TestFalse(TEXT("vuruş efekti"), Theme->HitImpactEffect.IsNull());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLPlayerFeedbackVoiceSet, "SoulsLike.Feedback.Player.OwnVoice",
	SLPlayerFeedbackTestHelpers::PlayerFeedbackTestFlags)
bool FSLPlayerFeedbackVoiceSet::RunTest(const FString& Parameters)
{
	using namespace SLPlayerFeedbackTestHelpers;
	const ASLPlayerCharacter* Player = PlayerDefaults();
	const ASLEnemyCharacter* Boss = BossDefaults();
	if (!TestNotNull(TEXT("oyuncu"), Player) || !TestNotNull(TEXT("boss"), Boss)) return false;
	const USLVoiceSet* Voice = Player->GetVoiceSet();
	if (!TestNotNull(TEXT("oyuncunun sesi"), Voice)) return false;
	TestTrue(TEXT("boss'un sesi değil"), Voice != Boss->GetVoiceSet());
	TestTrue(TEXT("saldırı"), Voice->Attack.Num() > 0);
	TestTrue(TEXT("acı"), Voice->Pain.Num() > 0);
	TestTrue(TEXT("ölüm"), Voice->Death.Num() > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLPlayerFeedbackGrunts, "SoulsLike.Feedback.Player.HeavySwingGrunts",
	SLPlayerFeedbackTestHelpers::PlayerFeedbackTestFlags)
bool FSLPlayerFeedbackGrunts::RunTest(const FString& Parameters)
{
	// Ağır saldırıya başlarken oyuncu da efor sesi çıkarır (uyarı parıltısı yalnızca düşmanda kalır)
	UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	if (!TestNotNull(TEXT("oyuncu sınıfı"), PlayerClass)) return false;
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASLPlayerCharacter* Player = World.Get()->SpawnActor<ASLPlayerCharacter>(PlayerClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("oyuncu"), Player)) return false;
	USLCombatComponent* Combat = Player->FindComponentByClass<USLCombatComponent>();
	if (!TestNotNull(TEXT("dövüş bileşeni"), Combat)) return false;
	const float Before = Combat->GetLastVoiceTime();
	Combat->PlayTelegraph(ESLAttackColor::None, /*bFirstStep*/ true, /*bHeavyVoice*/ true);
	TestTrue(TEXT("ses çaldı"), Combat->GetLastVoiceTime() > Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLPlayerFeedbackGround, "SoulsLike.Feedback.Player.HeavyGroundForPlayer",
	SLPlayerFeedbackTestHelpers::PlayerFeedbackTestFlags)
bool FSLPlayerFeedbackGround::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("oyuncu ağır vuruşu yeri sarsar"), SLFeedbackFX::ShouldPlayHeavyGround(false, true, ESLAttackType::Heavy));
	TestFalse(TEXT("oyuncu hafif vuruşu sarsmaz"), SLFeedbackFX::ShouldPlayHeavyGround(false, true, ESLAttackType::Light));
	TestFalse(TEXT("sıradan düşman ağır vuruşu sarsmaz"), SLFeedbackFX::ShouldPlayHeavyGround(false, false, ESLAttackType::Heavy));
	TestTrue(TEXT("boss ağır vuruşu sarsar"), SLFeedbackFX::ShouldPlayHeavyGround(true, false, ESLAttackType::Heavy));
	return true;
}

#endif
