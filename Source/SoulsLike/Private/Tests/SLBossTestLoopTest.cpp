// Deneme döngüsü: SL.Boss.TestString ile boss tek bir seriyi tekrar tekrar yapar.

#include "AI/SLBossRules.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossTestStringPick, "SoulsLike.Boss.TestLoop.FindsStringByName",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossTestStringPick::RunTest(const FString& Parameters)
{
	const TArray<FName> Names = { TEXT("Kesik uclu"), TEXT("Uzaktan Iai"), TEXT("Ucan kiliclar") };
	using SLBossRules::FindTestString;
	TestEqual(TEXT("boş: kapalı"), FindTestString(Names, TEXT("")), (int32)INDEX_NONE);
	TestEqual(TEXT("tam ad"), FindTestString(Names, TEXT("Ucan kiliclar")), 2);
	TestEqual(TEXT("büyük/küçük harf fark etmez"), FindTestString(Names, TEXT("UCAN KILICLAR")), 2);
	TestEqual(TEXT("parça yeter"), FindTestString(Names, TEXT("ucan")), 2);
	TestEqual(TEXT("sıra numarası da olur"), FindTestString(Names, TEXT("1")), 1);
	TestEqual(TEXT("bulunamadı: kapalı"), FindTestString(Names, TEXT("yok")), (int32)INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossTestQuery, "SoulsLike.Boss.TestLoop.ConsoleOverridesDetailsField",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossTestQuery::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("konsol boş: Details alanı"), SLBossRules::PickTestQuery(TEXT(""), TEXT("ucan")), FString(TEXT("ucan")));
	TestEqual(TEXT("konsol dolu: konsol kazanır"), SLBossRules::PickTestQuery(TEXT("iai"), TEXT("ucan")), FString(TEXT("iai")));
	TestEqual(TEXT("ikisi de boş: kapalı"), SLBossRules::PickTestQuery(TEXT(""), TEXT("")), FString());
	return true;
}

#endif
