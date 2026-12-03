// Kaçış: kısa adım, hemen ardından basılırsa takla (spec 2026-12-03 dodge step-roll).

#include "Abilities/SLDashAbility.h"
#include "Abilities/SLDodgeRules.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr float DodgeTestWindow = 0.25f;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgeFirstPressIsStep, "SoulsLike.Dodge.Rules.FirstPressIsStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgeFirstPressIsStep::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("ilk basış adım"),
		SLDodgeRules::ChooseMove(ESLDodgeMove::Step, -100.f, 5.f, DodgeTestWindow) == ESLDodgeMove::Step);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgeInsideWindowIsRoll, "SoulsLike.Dodge.Rules.PressInsideWindowAfterStepIsRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgeInsideWindowIsRoll::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("adımdan hemen sonra takla"),
		SLDodgeRules::ChooseMove(ESLDodgeMove::Step, 5.f, 5.2f, DodgeTestWindow) == ESLDodgeMove::Roll);
	TestTrue(TEXT("pencerenin tam sınırında da takla"),
		SLDodgeRules::ChooseMove(ESLDodgeMove::Step, 5.f, 5.25f, DodgeTestWindow) == ESLDodgeMove::Roll);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgeAfterWindowIsStep, "SoulsLike.Dodge.Rules.PressAfterWindowIsStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgeAfterWindowIsStep::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("pencere geçince yine adım"),
		SLDodgeRules::ChooseMove(ESLDodgeMove::Step, 5.f, 5.3f, DodgeTestWindow) == ESLDodgeMove::Step);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgeRollNeverChains, "SoulsLike.Dodge.Rules.RollNeverChainsToRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgeRollNeverChains::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("taklanın ardından adım"),
		SLDodgeRules::ChooseMove(ESLDodgeMove::Roll, 5.f, 5.1f, DodgeTestWindow) == ESLDodgeMove::Step);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgeAnimFitsMove, "SoulsLike.Dodge.Rules.RollAnimationFitsRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgeAnimFitsMove::RunTest(const FString& Parameters)
{
	// 1,83 sn'lik takla animasyonu 0,48 sn'lik taklaya sığmalı (yoksa karakter takla atarken kayar)
	TestEqual(TEXT("animasyon hareket süresine sığar"), SLDodgeRules::FitMontageRate(1.83f, 0.48f), 1.83f / 0.48f, 0.001f);
	TestEqual(TEXT("süre yoksa normal hız"), SLDodgeRules::FitMontageRate(1.83f, 0.f), 1.f);
	TestEqual(TEXT("animasyon yoksa normal hız"), SLDodgeRules::FitMontageRate(0.f, 0.48f), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgePerfectDodgeResetsChain, "SoulsLike.Dodge.Chain.PerfectDodgeResetsChain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgePerfectDodgeResetsChain::RunTest(const FString& Parameters)
{
	USLDashAbility* Dash = NewObject<USLDashAbility>();
	Dash->RecordMoveEnd(ESLDodgeMove::Step, 5.f);
	TestTrue(TEXT("adımdan hemen sonra takla"), Dash->PeekNextMove(5.1f, DodgeTestWindow) == ESLDodgeMove::Roll);
	// Kusursuz kaçış adımı keser: sıradaki basış takla olup boss'tan uzaklaştırmasın
	Dash->ResetChain();
	TestTrue(TEXT("zincir sıfırlanınca adım"), Dash->PeekNextMove(5.1f, DodgeTestWindow) == ESLDodgeMove::Step);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgeSettingsShape, "SoulsLike.Dodge.Settings.StepIsShortRollIsLonger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgeSettingsShape::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	TestTrue(TEXT("adım kısa (ışınlanma gibi değil)"), Feel->DashDistance <= 200.f);
	TestTrue(TEXT("takla adımdan uzun"), Feel->RollDistance > Feel->DashDistance);
	TestTrue(TEXT("takla adımdan uzun sürer"), Feel->RollDuration > Feel->DashDuration);
	TestTrue(TEXT("zincir penceresi var"), Feel->RollChainWindow > 0.f);
	TestEqual(TEXT("hayalet yok"), Feel->GhostCount, 0);
	TestFalse(TEXT("toz efekti atanmış"), Feel->DashDustEffect.IsNull());
	return true;
}

#endif
