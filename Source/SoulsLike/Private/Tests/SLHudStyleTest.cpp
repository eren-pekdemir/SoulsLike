// HUD: Sha Chi barı durumunu renkle söyler (normal / kritik / tükenmiş nabız).

#include "UI/SLHudStyle.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHudShaChiColor, "SoulsLike.UI.HudStyle.ShaChiColor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLHudShaChiColor::RunTest(const FString& Parameters)
{
	using namespace SLHudStyle;
	TestTrue(TEXT("dolu: altın"), ShaChiColor(0.8f, false, 0.f).Equals(ShaChi));
	TestTrue(TEXT("kritik: kızıl"), ShaChiColor(ShaChiCriticalRatio, false, 0.f).Equals(ShaChiCritical));
	const FLinearColor A = ShaChiColor(0.f, true, 0.f);
	const FLinearColor B = ShaChiColor(0.f, true, 0.5f / BrokenPulseHz);
	TestFalse(TEXT("tükenmiş: nabız atar"), A.Equals(B, 0.05f));
	TestTrue(TEXT("tükenmiş: kritikten farklı"), !A.Equals(ShaChiCritical, 0.05f) || !B.Equals(ShaChiCritical, 0.05f));
	return true;
}

#endif
