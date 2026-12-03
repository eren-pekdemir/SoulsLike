// Normal düşman varsayılanları: süper zırh yok, boss değil (bitirici öldürür).

#include "Characters/SLEnemyCharacter.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossCharacterDefaults, "SoulsLike.Boss.Character.Defaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossCharacterDefaults::RunTest(const FString& Parameters)
{
	const ASLEnemyCharacter* Enemy = GetDefault<ASLEnemyCharacter>();
	TestFalse(TEXT("süper zırh yok"), Enemy->HasHyperArmor());
	TestFalse(TEXT("boss değil"), Enemy->IsBoss());
	return true;
}

#endif
