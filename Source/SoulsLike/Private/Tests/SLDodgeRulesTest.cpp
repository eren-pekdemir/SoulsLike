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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgeRollChainsToRoll, "SoulsLike.Dodge.Rules.RollChainsToRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgeRollChainsToRoll::RunTest(const FString& Parameters)
{
	// Shift'e art arda basıldıkça takla sürer; ara verince yine adımla başlar
	TestTrue(TEXT("taklanın hemen ardından yine takla"),
		SLDodgeRules::ChooseMove(ESLDodgeMove::Roll, 5.f, 5.1f, DodgeTestWindow) == ESLDodgeMove::Roll);
	TestTrue(TEXT("ara verince adım"),
		SLDodgeRules::ChooseMove(ESLDodgeMove::Roll, 5.f, 6.f, DodgeTestWindow) == ESLDodgeMove::Step);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgeRollFaces, "SoulsLike.Dodge.Rules.RollFacesMoveDirectionEvenLocked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgeRollFaces::RunTest(const FString& Parameters)
{
	// Kilitliyken de takla gittiği yöne atılır (takla animasyonu ileri yuvarlanır); adım hedefe bakar
	TestTrue(TEXT("kilitsiz adım yöne döner"), SLDodgeRules::FacesMoveDirection(false, false));
	TestTrue(TEXT("kilitli takla yöne döner"), SLDodgeRules::FacesMoveDirection(true, true));
	TestFalse(TEXT("kilitli adım hedefe bakar"), SLDodgeRules::FacesMoveDirection(true, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgeRollRate, "SoulsLike.Dodge.Rules.RollAnimTravelFitsRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgeRollRate::RunTest(const FString& Parameters)
{
	// Animasyonun yuvarlanan kısmı (ilk %75) hareket süresine sığar; kalkış hareket bitince oynar
	TestEqual(TEXT("yuvarlanma kısmı sığar"), SLDodgeRules::RollMontageRate(1.33f, 0.7f, 0.75f), 1.33f * 0.75f / 0.7f, 0.001f);
	TestEqual(TEXT("süre yoksa normal hız"), SLDodgeRules::RollMontageRate(1.33f, 0.f, 0.75f), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDodgeRollEase, "SoulsLike.Dodge.Rules.RollSlowsDownAtEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLDodgeRollEase::RunTest(const FString& Parameters)
{
	// Takla hızı sonda yavaşlar (birden durmaz); ortalama 1 = toplam mesafe değişmez
	const TArray<FVector2f> Keys = SLDodgeRules::RollStrengthKeys();
	if (!TestTrue(TEXT("en az iki anahtar, 0'dan 1'e"), Keys.Num() >= 2 && Keys[0].X == 0.f && Keys.Last().X == 1.f)) return false;
	float Area = 0.f;
	for (int32 i = 1; i < Keys.Num(); ++i) Area += (Keys[i].X - Keys[i - 1].X) * 0.5f * (Keys[i].Y + Keys[i - 1].Y);
	TestEqual(TEXT("ortalama güç 1"), Area, 1.f, 0.01f);
	TestTrue(TEXT("başta hızlı"), Keys[0].Y > 1.f);
	TestTrue(TEXT("sonda yavaş"), Keys.Last().Y < 0.5f);
	return true;
}

#endif
