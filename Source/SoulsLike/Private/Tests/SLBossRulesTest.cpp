// Boss karar kuralları için birim testleri (SLBossRules). Çalıştır:
// UnrealEditor-Cmd SoulsLike.uproject -ExecCmds="Automation RunTests SoulsLike.Boss;Quit" -unattended -nullrhi

#include "AI/SLBossRules.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace SLBossRules;

namespace
{
	constexpr EAutomationTestFlags BossRulesTestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	FStringCandidate MakeRulesCandidate(int32 Index, float MinRange, float MaxRange, float Weight,
		float CooldownUntil = 0.f, uint8 PhaseMask = 0b01)
	{
		FStringCandidate C;
		C.Index = Index;
		C.MinRange = MinRange;
		C.MaxRange = MaxRange;
		C.Weight = Weight;
		C.CooldownUntil = CooldownUntil;
		C.PhaseMask = PhaseMask;
		return C;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossRulesChooseFiltersPhase, "SoulsLike.Boss.Rules.ChooseString_FiltersPhase", BossRulesTestFlags)
bool FSLBossRulesChooseFiltersPhase::RunTest(const FString& Parameters)
{
	const TArray<FStringCandidate> Candidates = { MakeRulesCandidate(0, 0.f, 220.f, 1.f, 0.f, 0b10) };
	for (const float Roll : { 0.f, 0.5f, 0.99f })
	{
		TestEqual(TEXT("faz 2 serisi faz 1'de seçilmez"),
			ChooseString(Candidates, 100.f, 0.f, 1, INDEX_NONE, 0.35f, 350.f, Roll), (int32)INDEX_NONE);
	}
	TestEqual(TEXT("faz 2'de seçilir"), ChooseString(Candidates, 100.f, 0.f, 2, INDEX_NONE, 0.35f, 350.f, 0.5f), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossRulesChooseCooldown, "SoulsLike.Boss.Rules.ChooseString_RespectsCooldown", BossRulesTestFlags)
bool FSLBossRulesChooseCooldown::RunTest(const FString& Parameters)
{
	const TArray<FStringCandidate> Candidates = { MakeRulesCandidate(0, 0.f, 220.f, 1.f, 10.f) };
	TestEqual(TEXT("bekleme bitmeden seçilmez"),
		ChooseString(Candidates, 100.f, 5.f, 1, INDEX_NONE, 0.35f, 350.f, 0.5f), (int32)INDEX_NONE);
	TestEqual(TEXT("bekleme bitince seçilir"),
		ChooseString(Candidates, 100.f, 10.f, 1, INDEX_NONE, 0.35f, 350.f, 0.5f), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossRulesChooseRange, "SoulsLike.Boss.Rules.ChooseString_RangeAndApproach", BossRulesTestFlags)
bool FSLBossRulesChooseRange::RunTest(const FString& Parameters)
{
	const TArray<FStringCandidate> Candidates = { MakeRulesCandidate(0, 0.f, 220.f, 1.f) };
	TestEqual(TEXT("yürüyerek ulaşılır"), ChooseString(Candidates, 500.f, 0.f, 1, INDEX_NONE, 0.35f, 350.f, 0.5f), 0);
	TestEqual(TEXT("çok uzak"), ChooseString(Candidates, 600.f, 0.f, 1, INDEX_NONE, 0.35f, 350.f, 0.5f), (int32)INDEX_NONE);

	const TArray<FStringCandidate> Far = { MakeRulesCandidate(0, 300.f, 600.f, 1.f) };
	TestEqual(TEXT("MinRange altında seçilmez"), ChooseString(Far, 100.f, 0.f, 1, INDEX_NONE, 0.35f, 350.f, 0.5f), (int32)INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossRulesChooseRepeat, "SoulsLike.Boss.Rules.ChooseString_RepeatPenalty", BossRulesTestFlags)
bool FSLBossRulesChooseRepeat::RunTest(const FString& Parameters)
{
	// Ağırlıklar 0,35 (son kullanılan) ve 1: toplam 1,35, zar 0,3*1,35 = 0,405 > 0,35 -> 1
	const TArray<FStringCandidate> Candidates = { MakeRulesCandidate(0, 0.f, 220.f, 1.f), MakeRulesCandidate(1, 0.f, 220.f, 1.f) };
	TestEqual(TEXT("son kullanılan cezalı"), ChooseString(Candidates, 100.f, 0.f, 1, 0, 0.35f, 350.f, 0.3f), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossRulesOpening, "SoulsLike.Boss.Rules.OpeningDuration_Values", BossRulesTestFlags)
bool FSLBossRulesOpening::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("faz 1 ıska"), OpeningDuration(1.f, 0.8f, true, 1, 0.75f), 1.8f, 1e-4f);
	TestEqual(TEXT("faz 2 isabet"), OpeningDuration(1.f, 0.8f, false, 2, 0.75f), 0.75f, 1e-4f);
	TestEqual(TEXT("faz 2 ıska"), OpeningDuration(1.f, 0.8f, true, 2, 0.75f), 1.55f, 1e-4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossRulesPhaseShift, "SoulsLike.Boss.Rules.PhaseShiftNotOnLethal", BossRulesTestFlags)
bool FSLBossRulesPhaseShift::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("ölümcül vuruş faz başlatmaz"), ShouldStartPhaseShift(400.f, 0.f, 600.f, 0.5f, false));
	TestTrue(TEXT("eşiği geçen vuruş"), ShouldStartPhaseShift(400.f, 250.f, 600.f, 0.5f, false));
	TestFalse(TEXT("bir kez"), ShouldStartPhaseShift(400.f, 250.f, 600.f, 0.5f, true));
	TestFalse(TEXT("zaten eşiğin altında"), ShouldStartPhaseShift(290.f, 250.f, 600.f, 0.5f, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossRulesFinisher, "SoulsLike.Boss.Rules.FinisherKillsWhenLow", BossRulesTestFlags)
bool FSLBossRulesFinisher::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("hasar"), FinisherDamage(600.f, 0.3f), 180.f, 1e-3f);
	TestTrue(TEXT("eşit can öldürür"), FinisherIsLethal(180.f, 180.f));
	TestFalse(TEXT("fazla can öldürmez"), FinisherIsLethal(181.f, 180.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossRulesKeepCombo, "SoulsLike.Boss.Rules.ComboContinuesOnlyInReach", BossRulesTestFlags)
bool FSLBossRulesKeepCombo::RunTest(const FString& Parameters)
{
	// Iskalasa da kombo sürer: oyuncu erişimdeyse ona dönüp sonraki adımı vurur...
	TestTrue(TEXT("yakında: devam"), SLBossRules::ShouldContinueCombo(300.f, 600.f));
	TestTrue(TEXT("tam sınırda: devam"), SLBossRules::ShouldContinueCombo(600.f, 600.f));
	// ...uzaklaştıysa havayı kesmez: kalan adımları bırakır, yaklaşıp serinin sonraki halkasına geçer
	TestFalse(TEXT("uzakta: bırak"), SLBossRules::ShouldContinueCombo(900.f, 600.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossLinkColor, "SoulsLike.Boss.Rules.LinkColorOverride", BossRulesTestFlags)
bool FSLBossLinkColor::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("dizi rengi geçerli"), ResolveLinkColor(true, ESLAttackColor::Red, ESLAttackColor::None) == ESLAttackColor::Red);
	TestTrue(TEXT("dizi renksiz yapabilir"), ResolveLinkColor(true, ESLAttackColor::None, ESLAttackColor::Blue) == ESLAttackColor::None);
	TestTrue(TEXT("ezmezse yeteneğin rengi"), ResolveLinkColor(false, ESLAttackColor::Red, ESLAttackColor::Blue) == ESLAttackColor::Blue);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossEndLinkEarly, "SoulsLike.Boss.Rules.EndLinkEarlyInCancelWindow", BossRulesTestFlags)
bool FSLBossEndLinkEarly::RunTest(const FString& Parameters)
{
	// Vuruşlar bitti ve iptal penceresi kısa bir süredir açık: toparlanma kuyruğu beklenmez
	TestTrue(TEXT("pencere yeterince açık: bitir"), ShouldEndLinkEarly(true, true, false, 0.25f, 0.2f));
	TestFalse(TEXT("pencere yeni açıldı: vuruş okunsun"), ShouldEndLinkEarly(true, true, false, 0.1f, 0.2f));
	TestFalse(TEXT("pencere kapalı"), ShouldEndLinkEarly(true, false, false, 1.f, 0.2f));
	TestFalse(TEXT("kombo adımları sürüyor"), ShouldEndLinkEarly(false, true, false, 1.f, 0.2f));
	// Skill 6: iptal penceresi ikinci kesikle çakışıyor, kılıç inmeden kesiliyordu
	TestFalse(TEXT("kılıç izi açık: vuruş bitsin"), ShouldEndLinkEarly(true, true, true, 1.f, 0.2f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossNeverPauses, "SoulsLike.Boss.Rules.BossNeverPausesWhileWaiting", BossRulesTestFlags)
bool FSLBossNeverPauses::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("boss beklerken dikilmez"), ShouldPauseWhileWaiting(true, 1.f, 0.f));
	TestTrue(TEXT("sıradan düşman zar tutarsa durur"), ShouldPauseWhileWaiting(false, 0.3f, 0.1f));
	TestFalse(TEXT("sıradan düşman zar tutmazsa dolaşır"), ShouldPauseWhileWaiting(false, 0.3f, 0.5f));
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossCloseInAfterRetreat, "SoulsLike.Boss.Rules.CloseInAfterRetreat", BossRulesTestFlags)
bool FSLBossCloseInAfterRetreat::RunTest(const FString& Parameters)
{
	TArray<FStringCandidate> Candidates;
	FStringCandidate& Plain = Candidates.AddDefaulted_GetRef();
	Plain.Index = 0; Plain.MinRange = 0.f; Plain.MaxRange = 220.f; Plain.Weight = 1.f; Plain.PhaseMask = 0b11;
	FStringCandidate& Closer = Candidates.AddDefaulted_GetRef();
	Closer.Index = 1; Closer.MinRange = 300.f; Closer.MaxRange = 600.f; Closer.Weight = 0.5f; Closer.PhaseMask = 0b11;
	Closer.CooldownUntil = 10.f; Closer.bGapCloser = true;

	// Geri sekmeden sonra uzaktayız: atılma skili bekleme süresinde olsa da gelir
	TestEqual(TEXT("sekmeden sonra atılma skili"), ChooseString(Candidates, 900.f, 5.f, 1, INDEX_NONE, 0.35f, 350.f, 0.1f, true), 1);
	TestEqual(TEXT("normalde bekleme süresine uyar"), ChooseString(Candidates, 900.f, 5.f, 1, INDEX_NONE, 0.35f, 350.f, 0.1f, false), (int32)INDEX_NONE);
	// Atılma skili uymuyorsa (çok yakın) normal seçime döner
	TestEqual(TEXT("uygun atılma yoksa normal"), ChooseString(Candidates, 100.f, 5.f, 1, INDEX_NONE, 0.35f, 350.f, 0.1f, true), 0);
	return true;
}

#endif
