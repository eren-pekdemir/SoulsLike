// Sha Chi kırılmasının ödülü: sersemleyen düşmana oyuncunun vuruşları fazla hasar verir.

#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLHitPolish.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLStunReward, "SoulsLike.Combat.StunReward.ExhaustedTakesBonusDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLStunReward::RunTest(const FString& Parameters)
{
	const float Bonus = GetDefault<USLCombatFeelSettings>()->StunnedDamageMultiplier;
	TestTrue(TEXT("ödül hissedilir (en az 1.5 kat)"), Bonus >= 1.5f);
	TestEqual(TEXT("sersemleyen düşmana kat kat"), SLHitPolish::StunnedDamage(20.f, true, true, 2.f), 40.f);
	TestEqual(TEXT("sersemlemiyorsa aynen"), SLHitPolish::StunnedDamage(20.f, true, false, 2.f), 20.f);
	TestEqual(TEXT("düşman oyuncuya ödül almaz"), SLHitPolish::StunnedDamage(20.f, false, true, 2.f), 20.f);
	TestEqual(TEXT("1'in altındaki çarpan hasarı azaltmaz"), SLHitPolish::StunnedDamage(20.f, true, true, 0.5f), 20.f);
	return true;
}

#endif
