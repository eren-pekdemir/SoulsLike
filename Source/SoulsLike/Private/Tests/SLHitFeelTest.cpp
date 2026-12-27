// Vuruş hissi: sendeleyen/tükenmiş düşman her vuruşta tepki verir; vurulan geri kayar.

#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLHitFeelTestHelpers
{
	constexpr EAutomationTestFlags HitFeelTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitFeelReaction, "SoulsLike.Combat.HitFeel.ReactsWhileStaggered",
	SLHitFeelTestHelpers::HitFeelTestFlags)
bool FSLHitFeelReaction::RunTest(const FString& Parameters)
{
	using R = ESLHitReaction;
	TestTrue(TEXT("normal: irkilir"), ASLCharacterBase::PickHitReaction(false, false, false) == R::HitReact);
	TestTrue(TEXT("hyper armor: irkilmez"), ASLCharacterBase::PickHitReaction(false, false, true) == R::None);
	TestTrue(TEXT("sendeliyken: sendeleme tepkisi tekrar"), ASLCharacterBase::PickHitReaction(true, false, false) == R::StaggerReplay);
	TestTrue(TEXT("hyper armor'lı boss sendeliyken de tepki verir"), ASLCharacterBase::PickHitReaction(true, false, true) == R::StaggerReplay);
	TestTrue(TEXT("yerde yatan: tepki yok"), ASLCharacterBase::PickHitReaction(true, true, true) == R::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitFeelKnockback, "SoulsLike.Combat.HitFeel.Knockback",
	SLHitFeelTestHelpers::HitFeelTestFlags)
bool FSLHitFeelKnockback::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	TestEqual(TEXT("hafif ~25 cm"), ASLCharacterBase::HitKnockback(ESLAttackType::Light, false, Feel), 25.f);
	TestEqual(TEXT("ağır ~50 cm"), ASLCharacterBase::HitKnockback(ESLAttackType::Heavy, false, Feel), 50.f);
	TestEqual(TEXT("sendeliyken 1,5 kat"), ASLCharacterBase::HitKnockback(ESLAttackType::Heavy, true, Feel), 75.f);
	return true;
}

#endif
