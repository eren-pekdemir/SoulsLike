// İnfaz (bitirici) sürerken boss hareket etmemeli ve faz geçişi beklemeli (inceleme I1, I2).

#include "AI/SLBossPhaseComponent.h"
#include "AI/SLEnemyBrainComponent.h"
#include "Misc/AutomationTest.h"
#include "SLGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossExecutionHoldsBoss, "SoulsLike.Boss.Execution.BeingExecutedHoldsBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossExecutionHoldsBoss::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("infaz edilen düşman meşgul (seri başlatmaz, yürümez)"),
		USLEnemyBrainComponent::GetBusyTags().HasTagExact(SLGameplayTags::State_BeingExecuted));
	TestTrue(TEXT("faz geçişi infaz bitene kadar bekler"),
		USLBossPhaseComponent::GetShiftWaitTags().HasTagExact(SLGameplayTags::State_BeingExecuted));
	TestTrue(TEXT("yerde yatarken de bekler"),
		USLBossPhaseComponent::GetShiftWaitTags().HasTagExact(SLGameplayTags::State_Down));
	return true;
}

#endif
