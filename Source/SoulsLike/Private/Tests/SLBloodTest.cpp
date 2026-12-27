// Kan: vuruşun gövdedeki gerçek noktasından, kılıcın kesme yönüne fışkırır; yere leke düşer.

#include "Combat/SLFeedbackFX.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLBloodTestHelpers
{
	constexpr EAutomationTestFlags BloodTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBloodAnchor, "SoulsLike.Combat.Blood.StartsOnTheBody", SLBloodTestHelpers::BloodTestFlags)
bool FSLBloodAnchor::RunTest(const FString& Parameters)
{
	// Kapsül yüzeyindeki (gövdeden 30 cm uzak) vuruş noktası kemiğe doğru gövde yüzeyine çekilir
	const FVector Bone(0.f, 0.f, 120.f);
	const FVector OnCapsule(45.f, 0.f, 120.f);
	const FVector Anchor = SLFeedbackFX::BloodAnchor(OnCapsule, Bone, 15.f);
	TestEqual(TEXT("gövde yüzeyinde"), FVector::Dist(Anchor, Bone), 15.0, 0.01);
	TestTrue(TEXT("vuruş tarafında"), Anchor.X > 0.f);
	// Zaten gövdenin içindeyse yerinde kalır
	const FVector Inside(8.f, 0.f, 125.f);
	TestTrue(TEXT("içerideki nokta yerinde"), SLFeedbackFX::BloodAnchor(Inside, Bone, 15.f).Equals(Inside, 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBloodDirection, "SoulsLike.Combat.Blood.SpraysOutAlongTheCut", SLBloodTestHelpers::BloodTestFlags)
bool FSLBloodDirection::RunTest(const FString& Parameters)
{
	// Yara dışa (+X) bakıyor, kılıç soldan sağa (+Y) savruldu: kan dışarı ve kesik yönünde
	const FVector Dir = SLFeedbackFX::BloodDirection(FVector(0.f, 100.f, 0.f), FVector(1.f, 0.f, 0.f));
	TestTrue(TEXT("dışarı"), Dir.X > 0.5f);
	TestTrue(TEXT("kesik yönünde"), Dir.Y > 0.3f);
	TestEqual(TEXT("birim"), Dir.Size(), 1.0, 1e-3);
	// Savrulma bilinmiyorsa düz dışarı
	TestTrue(TEXT("savrulma yok: dışarı"), SLFeedbackFX::BloodDirection(FVector::ZeroVector, FVector(1.f, 0.f, 0.f)).Equals(FVector(1.f, 0.f, 0.f), 1e-3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBloodDecal, "SoulsLike.Combat.Blood.DropsOnTheGround", SLBloodTestHelpers::BloodTestFlags)
bool FSLBloodDecal::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	const UMaterialInterface* Decal = Feel->BloodDecalMaterial.LoadSynchronous();
	if (!TestNotNull(TEXT("yer kanı malzemesi"), Decal)) return false;
	TestTrue(TEXT("decal malzemesi"), Decal->GetMaterial() && Decal->GetMaterial()->MaterialDomain == MD_DeferredDecal);
	TestTrue(TEXT("leke boyu makul"), Feel->BloodDecalSize.X >= 20.f && Feel->BloodDecalSize.Y > Feel->BloodDecalSize.X && Feel->BloodDecalSize.Y <= 120.f);
	TestTrue(TEXT("bir süre kalır"), Feel->BloodDecalLifetime >= 10.f);
	return true;
}

#endif
