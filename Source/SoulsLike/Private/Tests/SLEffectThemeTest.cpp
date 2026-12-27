// Düşmana özel efekt teması: bir düşmanın tüm efektleri tek renk (PBZ). Boş alan genel ayarlara düşer.

#include "Combat/SLEffectTheme.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Characters/SLEnemyCharacter.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	const TCHAR* ThemeTestDemonImpact = TEXT("/Game/ParagonCountess/FX/Particles/Abilities/Primary/FX/p_CountessImpact.p_CountessImpact");
	const TCHAR* ThemeTestTrailA = TEXT("/Game/TrailPack/Particles/Niagara/Dark/Sword/NS_DarkTrail.NS_DarkTrail");
	const TCHAR* ThemeTestTrailB = TEXT("/Game/TrailPack/Particles/Niagara/Strong/Trail/NS_Strong.NS_Strong");

	USLCombatFeelSettings* MakeThemeTestGlobal()
	{
		USLCombatFeelSettings* Global = NewObject<USLCombatFeelSettings>();
		Global->SwingTrail = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(ThemeTestTrailA));
		Global->HeavySwingTrail = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(ThemeTestTrailB));
		Global->HitImpactEffect = TSoftObjectPtr<UFXSystemAsset>(FSoftObjectPath(ThemeTestTrailA));
		return Global;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLThemeNone, "SoulsLike.Feedback.Theme.NoThemeUsesGlobal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLThemeNone::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Global = MakeThemeTestGlobal();
	TestEqual(TEXT("hafif iz genel"), SLFeedbackFX::ResolveTrail(nullptr, Global, false).ToString(),
		Global->SwingTrail.ToString());
	TestEqual(TEXT("ağır iz genel"), SLFeedbackFX::ResolveTrail(nullptr, Global, true).ToString(),
		Global->HeavySwingTrail.ToString());
	TestEqual(TEXT("vuruş genel"), SLFeedbackFX::ResolveImpact(nullptr, Global).ToString(),
		Global->HitImpactEffect.ToString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLThemeWins, "SoulsLike.Feedback.Theme.ThemeWins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLThemeWins::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Global = MakeThemeTestGlobal();
	USLEffectTheme* Theme = NewObject<USLEffectTheme>();
	Theme->SwingTrail = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(ThemeTestTrailB));
	Theme->HeavySwingTrail = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(ThemeTestTrailA));
	Theme->HitImpactEffect = TSoftObjectPtr<UFXSystemAsset>(FSoftObjectPath(ThemeTestDemonImpact));
	TestEqual(TEXT("hafif iz temadan"), SLFeedbackFX::ResolveTrail(Theme, Global, false).ToString(),
		Theme->SwingTrail.ToString());
	TestEqual(TEXT("ağır iz temadan"), SLFeedbackFX::ResolveTrail(Theme, Global, true).ToString(),
		Theme->HeavySwingTrail.ToString());
	TestEqual(TEXT("vuruş temadan"), SLFeedbackFX::ResolveImpact(Theme, Global).ToString(),
		Theme->HitImpactEffect.ToString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLThemeHeavyFallback, "SoulsLike.Feedback.Theme.HeavyFallsBackToThemeLight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLThemeHeavyFallback::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Global = MakeThemeTestGlobal();
	USLEffectTheme* Theme = NewObject<USLEffectTheme>();
	Theme->SwingTrail = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(ThemeTestDemonImpact));
	// Tema rengi korunsun: ağır iz boşsa temanın hafif izi, genelin ağır izi değil
	TestEqual(TEXT("ağır iz temanın hafif izine düşer"), SLFeedbackFX::ResolveTrail(Theme, Global, true).ToString(),
		Theme->SwingTrail.ToString());
	TestEqual(TEXT("boş vuruş genele düşer"), SLFeedbackFX::ResolveImpact(Theme, Global).ToString(),
		Global->HitImpactEffect.ToString());
	TestTrue(TEXT("genel ayar yoksa çökmez, boş döner"), SLFeedbackFX::ResolveImpact(nullptr, nullptr).IsNull());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLThemeBossRedBlack, "SoulsLike.Feedback.Content.BossHasRedBlackTheme",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLThemeBossRedBlack::RunTest(const FString& Parameters)
{
	const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	const ASLEnemyCharacter* Boss = BossClass ? BossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
	if (!TestNotNull(TEXT("boss yüklendi"), Boss)) return false;
	const USLEffectTheme* Theme = Boss->GetEffectTheme();
	if (!TestNotNull(TEXT("boss'un efekt teması var"), Theme)) return false;
	TestEqual(TEXT("vuruş kırmızı-siyah Countess yıldızı"), Theme->HitImpactEffect.ToString(),
		FString(ThemeTestDemonImpact));
	TestNotNull(TEXT("vuruş efekti yükleniyor"), Theme->HitImpactEffect.LoadSynchronous());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLImpactAlongSlash, "SoulsLike.Feedback.Impact.LiesAlongTheSlash",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLImpactAlongSlash::RunTest(const FString& Parameters)
{
	// Boss oyuncuya +X yönünde bakıyor, kılıç soldan sağa (+Y) savruluyor; yüzey normali boss'a dönük (-X)
	const FVector Forward = SLFeedbackFX::ImpactRotation(FVector(0, 300, 0), FVector(-1, 0, 0)).Vector();
	TestTrue(*FString::Printf(TEXT("çizgi kılıcın savrulduğu yönde (%s)"), *Forward.ToString()),
		Forward.Equals(FVector(0, 1, 0), 0.01f));
	// Kılıç hareketi yoksa eski davranış: yüzeyden dışarı
	TestTrue(TEXT("hareket yoksa normale bakar"),
		SLFeedbackFX::ImpactRotation(FVector::ZeroVector, FVector(-1, 0, 0)).Vector().Equals(FVector(-1, 0, 0), 0.01f));
	// Normal yoksa yine savrulma yönü
	TestTrue(TEXT("normal yoksa savrulma yönü"),
		SLFeedbackFX::ImpactRotation(FVector(0, 0, -50), FVector::ZeroVector).Vector().Equals(FVector(0, 0, -1), 0.01f));
	return true;
}

#endif
