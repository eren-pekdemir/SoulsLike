// Yetenek varsayılanları: oyuncu skilleri bugünkü gibi kalmalı, saldırılar varsayılan bloklanabilir.

#include "Abilities/SLMeleeAttackAbility.h"
#include "Abilities/SLSkillAbility.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossAbilitySkillDefaults, "SoulsLike.Boss.Abilities.SkillDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossAbilitySkillDefaults::RunTest(const FString& Parameters)
{
	const USLSkillAbility* Skill = GetDefault<USLSkillAbility>();
	TestTrue(TEXT("skill Focus kullanır"), Skill->UsesFocus());
	TestTrue(TEXT("skill dokunulmazlık verir"), Skill->GrantsInvulnerability());

	const USLMeleeAttackAbility* Melee = GetDefault<USLMeleeAttackAbility>();
	TestFalse(TEXT("saldırı bloklanabilir"), Melee->IsUnblockable());
	TestFalse(TEXT("başlamamış saldırının teması yok"), Melee->HadContactThisActivation());
	return true;
}

#endif
