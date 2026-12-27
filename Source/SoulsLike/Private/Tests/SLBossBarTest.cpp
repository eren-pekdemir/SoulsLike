// Boss barı: Sha Chi PBZ'deki gibi soldan sağa dolu, sağdan sola erir; fırça dokulu ve okunacak kalınlıkta.

#include "Blueprint/UserWidget.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"
#include "UI/SLBossBarWidget.h"
#include "UI/SLPlayerHUDWidget.h"
#include "UI/SLStatBarWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossShaChiBarLeftToRight, "SoulsLike.UI.BossBar.ShaChiLeftToRightTextured",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossShaChiBarLeftToRight::RunTest(const FString& Parameters)
{
	constexpr float MinGuardHeight = 6.f;
	FSLTestWorld World;
	USLBossBarWidget* Bar = CreateWidget<USLBossBarWidget>(World.Get(), USLBossBarWidget::StaticClass());
	if (!TestNotNull(TEXT("boss barı"), Bar)) return false;
	Bar->TakeWidget();   // ağacı kur

	const USLStatBarWidget* Guard = Bar->GetGuardBar();
	if (!TestNotNull(TEXT("Sha Chi barı"), Guard)) return false;
	TestFalse(TEXT("iki yandan değil soldan sağa"), Guard->IsFillFromCenter());
	TestNotNull(TEXT("fırça dokusu"), Guard->GetFillTexture());
	TestTrue(FString::Printf(TEXT("doku görünecek kalınlıkta (%.0f px)"), Guard->GetBarSize().Y), Guard->GetBarSize().Y >= MinGuardHeight);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHealthBarsTextured, "SoulsLike.UI.HealthBarsUseShaChiTexture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLHealthBarsTextured::RunTest(const FString& Parameters)
{
	// Bossun ve oyuncunun can barı da Sha Chi'nin fırça dokusunu taşır, doku okunacak kalınlıkta
	constexpr float MinHeight = 6.f;
	FSLTestWorld World;
	USLBossBarWidget* Boss = CreateWidget<USLBossBarWidget>(World.Get(), USLBossBarWidget::StaticClass());
	USLPlayerHUDWidget* Hud = CreateWidget<USLPlayerHUDWidget>(World.Get(), USLPlayerHUDWidget::StaticClass());
	if (!TestNotNull(TEXT("boss barı"), Boss) || !TestNotNull(TEXT("oyuncu HUD"), Hud)) return false;
	Boss->TakeWidget();
	Hud->TakeWidget();
	for (const USLStatBarWidget* Health : { Boss->GetHealthBar(), Hud->GetHealthBar() })
	{
		if (!TestNotNull(TEXT("can barı"), Health)) continue;
		TestNotNull(TEXT("can barı fırça dokulu"), Health->GetFillTexture());
		TestTrue(FString::Printf(TEXT("can barı kalınlığı %.0f px"), Health->GetBarSize().Y), Health->GetBarSize().Y >= MinHeight);
	}
	return true;
}

#endif
