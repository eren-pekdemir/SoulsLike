// Seri verisi varsayılanları ve beynin eski (Attacks) yolu.

#include "AI/SLEnemyBrainComponent.h"
#include "AI/SLMoveSet.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags MoveSetTestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLMoveSetDefaults, "SoulsLike.Boss.MoveSet.MoveSetDefaults", MoveSetTestFlags)
bool FSLMoveSetDefaults::RunTest(const FString& Parameters)
{
	const FSLAttackString String;
	TestEqual(TEXT("varsayılan faz 1"), (int32)String.PhaseMask, 1);
	TestEqual(TEXT("açılış 0,8"), String.OpeningTime, 0.8f, 1e-4f);
	TestEqual(TEXT("faz 2 ölçeği 0,75"), GetDefault<USLMoveSet>()->Phase2OpeningScale, 0.75f, 1e-4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLMoveSetLegacyPath, "SoulsLike.Boss.MoveSet.LegacyAttacksPathWhenNoMoveSet", MoveSetTestFlags)
bool FSLMoveSetLegacyPath::RunTest(const FString& Parameters)
{
	// Dünyasız beyin: seri yok, seçim de yok; normal düşmanlar Attacks listesiyle sürer
	USLEnemyBrainComponent* Brain = NewObject<USLEnemyBrainComponent>();
	TestFalse(TEXT("seri seti yok"), Brain->HasMoveSet());
	TestEqual(TEXT("seri seçilmez"), Brain->ChooseString(100.f), (int32)INDEX_NONE);
	TestNull(TEXT("seri yok"), Brain->GetString(0));
	TestEqual(TEXT("faz 1 ile başlar"), Brain->GetPhase(), 1);
	TestFalse(TEXT("açılışta değil"), Brain->IsInOpening());
	return true;
}

#endif
