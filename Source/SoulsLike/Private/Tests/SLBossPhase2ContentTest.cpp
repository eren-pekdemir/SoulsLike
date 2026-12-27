// 2. faz belirgin güçlü: gösterişli seriler yalnızca 2. fazda açılır, açıklar kısalır, saldırılar hızlanır.

#include "AI/SLEnemyBrainComponent.h"
#include "AI/SLMoveSet.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLPresentationSettings.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossPhase2Stronger, "SoulsLike.Boss.Content.Phase2ClearlyStronger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossPhase2Stronger::RunTest(const FString& Parameters)
{
	const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	const ASLEnemyCharacter* Boss = BossClass ? BossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
	const USLMoveSet* MoveSet = Boss && Boss->GetBrain() ? Boss->GetBrain()->GetMoveSet() : nullptr;
	if (!TestNotNull(TEXT("boss seri listesi"), MoveSet)) return false;

	const TCHAR* Phase2Only[] = { TEXT("Ucan kiliclar"), TEXT("Hafif + Skill6"), TEXT("Skill9 + Hafif"),
		TEXT("Atilma Kesigi"), TEXT("Flurry + Iai"), TEXT("Hafif + Skill11") };
	for (const TCHAR* Name : Phase2Only)
	{
		const FSLAttackString* String = MoveSet->Strings.FindByPredicate([Name](const FSLAttackString& S) { return S.Name == FName(Name); });
		if (!TestNotNull(*FString::Printf(TEXT("seri %s"), Name), String)) continue;
		TestEqual(*FString::Printf(TEXT("%s yalnızca 2. fazda"), Name), (int32)String->PhaseMask, 0b10);
	}

	int32 Phase1 = 0, Phase2 = 0, Phase1Closers = 0;
	for (const FSLAttackString& S : MoveSet->Strings)
	{
		if (S.PhaseMask & 0b01) { ++Phase1; if (S.bGapCloser) ++Phase1Closers; }
		if (S.PhaseMask & 0b10) ++Phase2;
	}
	TestTrue(*FString::Printf(TEXT("2. faz çok daha zengin (%d / %d)"), Phase2, Phase1), Phase2 - Phase1 >= 6);
	TestTrue(*FString::Printf(TEXT("1. fazda da uzaktan yaklaşma var (%d)"), Phase1Closers), Phase1Closers >= 1);
	TestTrue(*FString::Printf(TEXT("2. fazda açıklar kısa (%.2f)"), MoveSet->Phase2OpeningScale), MoveSet->Phase2OpeningScale <= 0.6f);
	const float Rate = GetDefault<USLPresentationSettings>()->Phase2AttackRateScale;
	TestTrue(*FString::Printf(TEXT("2. fazda saldırılar hızlı (%.2f)"), Rate), Rate >= 1.2f);
	return true;
}

#endif
