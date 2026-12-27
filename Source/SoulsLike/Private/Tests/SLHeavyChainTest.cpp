// F zinciri: 1. ve 2. F ağır saldırı, pencere içindeki 3. F Focus yetiyorsa Flurry.

#include "Abilities/SLSkillAbility.h"
#include "Characters/SLPlayerCharacter.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLHeavyChainTestHelpers
{
	constexpr EAutomationTestFlags HeavyChainTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHeavyChainCountsPresses, "SoulsLike.Player.HeavyChain.CountsPresses",
	SLHeavyChainTestHelpers::HeavyChainTestFlags)
bool FSLHeavyChainCountsPresses::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("ilk basış"), ASLPlayerCharacter::NextHeavyPress(0, 99.f, 1.5f), 1);
	TestEqual(TEXT("pencere içinde ikinci"), ASLPlayerCharacter::NextHeavyPress(1, 0.4f, 1.5f), 2);
	TestEqual(TEXT("pencere içinde üçüncü"), ASLPlayerCharacter::NextHeavyPress(2, 1.2f, 1.5f), 3);
	TestEqual(TEXT("pencere kaçtı: baştan"), ASLPlayerCharacter::NextHeavyPress(2, 1.6f, 1.5f), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHeavyChainThirdPressIsSkill, "SoulsLike.Player.HeavyChain.ThirdPressIsSkill",
	SLHeavyChainTestHelpers::HeavyChainTestFlags)
bool FSLHeavyChainThirdPressIsSkill::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("3. basış, Focus yetiyor"), ASLPlayerCharacter::HeavyPressFiresSkill(3, 60.f, 50.f));
	TestFalse(TEXT("2. basış hep ağır"), ASLPlayerCharacter::HeavyPressFiresSkill(2, 100.f, 50.f));
	TestFalse(TEXT("Focus yetmiyor: ağır"), ASLPlayerCharacter::HeavyPressFiresSkill(3, 40.f, 50.f));
	TestTrue(TEXT("yetmeyip devam eden 4. basış"), ASLPlayerCharacter::HeavyPressFiresSkill(4, 60.f, 50.f));
	return true;
}

#endif
