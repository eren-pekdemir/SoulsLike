// Vuruş hissi paketi: flaş, kombo kapanışı, titreşim, infaz uygunluğu, müzik parçası seçimi

#include "Combat/SLHitPolish.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLHitPolishTestHelpers
{
	constexpr EAutomationTestFlags HitPolishTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishFlesh, "SoulsLike.Combat.HitPolish.FleshHitOnlyOnDamage",
	SLHitPolishTestHelpers::HitPolishTestFlags)
bool FSLHitPolishFlesh::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("isabet ete değer"), SLHitPolish::IsFleshHit(ESLHitResult::Hit));
	TestTrue(TEXT("yere düşüren vuruş da"), SLHitPolish::IsFleshHit(ESLHitResult::Knockdown));
	TestFalse(TEXT("blok: metal, et yok"), SLHitPolish::IsFleshHit(ESLHitResult::Blocked));
	TestFalse(TEXT("parry: et yok"), SLHitPolish::IsFleshHit(ESLHitResult::Parried));
	TestFalse(TEXT("gard kırılması: hasar yok"), SLHitPolish::IsFleshHit(ESLHitResult::GuardBroken));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishFlashColor, "SoulsLike.Combat.HitPolish.FlashColor",
	SLHitPolishTestHelpers::HitPolishTestFlags)
bool FSLHitPolishFlashColor::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* S = GetDefault<USLCombatFeelSettings>();
	TestEqual(TEXT("hafif: beyaz × parlaklık"), SLHitPolish::HitFlashColor(ESLAttackType::Light, false, S), S->HitFlashLightColor * S->HitFlashGlow);
	TestEqual(TEXT("ağır: sıcak"), SLHitPolish::HitFlashColor(ESLAttackType::Heavy, false, S), S->HitFlashHeavyColor * S->HitFlashGlow);
	TestEqual(TEXT("oyuncu vurulunca kırmızı (ağırda da)"), SLHitPolish::HitFlashColor(ESLAttackType::Heavy, true, S), S->HitFlashPlayerColor * S->HitFlashGlow);
	TestTrue(TEXT("ağır flaş hafiften farklı"), S->HitFlashHeavyColor != S->HitFlashLightColor);
	TestTrue(TEXT("flaş kısa (≤ 0,2 sn)"), S->HitFlashTime > 0.f && S->HitFlashTime <= 0.2f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishFlashAlpha, "SoulsLike.Combat.HitPolish.FlashFades",
	SLHitPolishTestHelpers::HitPolishTestFlags)
bool FSLHitPolishFlashAlpha::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("anında tam parlak"), SLHitPolish::HitFlashAlpha(0.f, 0.1f), 1.f);
	TestEqual(TEXT("yarıda yarı"), SLHitPolish::HitFlashAlpha(0.05f, 0.1f), 0.5f, 0.001f);
	TestEqual(TEXT("bitince 0"), SLHitPolish::HitFlashAlpha(0.1f, 0.1f), 0.f);
	TestEqual(TEXT("öncesi 0"), SLHitPolish::HitFlashAlpha(-0.01f, 0.1f), 0.f);
	TestEqual(TEXT("süre 0: hiç yok"), SLHitPolish::HitFlashAlpha(0.f, 0.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishCloser, "SoulsLike.Combat.HitPolish.ComboCloser",
	SLHitPolishTestHelpers::HitPolishTestFlags)
bool FSLHitPolishCloser::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("oyuncu, hafif zincir, son adım"), SLHitPolish::IsComboCloser(true, ESLAttackType::Light, true, 4));
	TestFalse(TEXT("ara adım değil"), SLHitPolish::IsComboCloser(true, ESLAttackType::Light, false, 4));
	TestFalse(TEXT("tek adımlı saldırı zincir değil"), SLHitPolish::IsComboCloser(true, ESLAttackType::Light, true, 1));
	TestFalse(TEXT("ağır saldırı zaten ağır"), SLHitPolish::IsComboCloser(true, ESLAttackType::Heavy, true, 3));
	TestFalse(TEXT("düşman kapanışı değil"), SLHitPolish::IsComboCloser(false, ESLAttackType::Light, true, 4));

	const USLCombatFeelSettings* S = GetDefault<USLCombatFeelSettings>();
	TestEqual(TEXT("donma 1,6 kat"), S->CloserHitStopScale, 1.6f);
	TestEqual(TEXT("sarsıntı 1,5 kat"), S->CloserShakeScale, 1.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishRumble, "SoulsLike.Combat.HitPolish.Rumble",
	SLHitPolishTestHelpers::HitPolishTestFlags)
bool FSLHitPolishRumble::RunTest(const FString& Parameters)
{
	USLCombatFeelSettings* S = NewObject<USLCombatFeelSettings>();
	const float Light = SLHitPolish::RumbleFor(ESLRumble::LightHit, S).Intensity;
	const float Heavy = SLHitPolish::RumbleFor(ESLRumble::HeavyHit, S).Intensity;
	TestTrue(TEXT("hafif vuruş titrer"), Light > 0.f);
	TestTrue(TEXT("ağır vuruş hafiften güçlü"), Heavy > Light);
	TestTrue(TEXT("vurulmak titrer"), SLHitPolish::RumbleFor(ESLRumble::TookHit, S).Intensity > 0.f);
	TestTrue(TEXT("parry titrer"), SLHitPolish::RumbleFor(ESLRumble::Parry, S).Duration > 0.f);

	S->bRumble = false;
	TestEqual(TEXT("kapalıyken titremez"), SLHitPolish::RumbleFor(ESLRumble::HeavyHit, S).Intensity, 0.f);
	TestEqual(TEXT("ayar yoksa titremez"), SLHitPolish::RumbleFor(ESLRumble::HeavyHit, nullptr).Intensity, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishExecution, "SoulsLike.Combat.HitPolish.ExecutionTarget",
	SLHitPolishTestHelpers::HitPolishTestFlags)
bool FSLHitPolishExecution::RunTest(const FString& Parameters)
{
	using SLHitPolish::IsExecutionTarget;
	constexpr float Range = 250.f;
	constexpr float MinDot = 0.3f;
	TestTrue(TEXT("tükenmiş, önde, menzilde"), IsExecutionTarget(true, false, false, 200.f, 0.9f, Range, MinDot));
	TestFalse(TEXT("tükenmemiş"), IsExecutionTarget(false, false, false, 200.f, 0.9f, Range, MinDot));
	TestFalse(TEXT("yerde yatıyor (yer bitiricisi var)"), IsExecutionTarget(true, true, false, 200.f, 0.9f, Range, MinDot));
	TestFalse(TEXT("ölü"), IsExecutionTarget(true, false, true, 200.f, 0.9f, Range, MinDot));
	TestFalse(TEXT("uzak"), IsExecutionTarget(true, false, false, 300.f, 0.9f, Range, MinDot));
	TestFalse(TEXT("arkamda"), IsExecutionTarget(true, false, false, 200.f, -0.5f, Range, MinDot));
	TestTrue(TEXT("menzil sınırında"), IsExecutionTarget(true, false, false, Range, MinDot, Range, MinDot));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishMusic, "SoulsLike.Combat.HitPolish.MusicTracks",
	SLHitPolishTestHelpers::HitPolishTestFlags)
bool FSLHitPolishMusic::RunTest(const FString& Parameters)
{
	using SLHitPolish::PhaseTrackIndex;
	TestEqual(TEXT("faz 1 -> ilk parça"), PhaseTrackIndex(1, 2), 0);
	TestEqual(TEXT("faz 2 -> ikinci parça"), PhaseTrackIndex(2, 2), 1);
	TestEqual(TEXT("tek parça: faz 2'de de o"), PhaseTrackIndex(2, 1), 0);
	TestEqual(TEXT("faz 0 bile ilk parça"), PhaseTrackIndex(0, 2), 0);
	TestEqual(TEXT("parça yok"), PhaseTrackIndex(1, 0), INDEX_NONE);

	const UObject* A = GetDefault<USLCombatFeelSettings>();
	const UObject* B = USLCombatFeelSettings::StaticClass();
	TestTrue(TEXT("sessizken yeni parça başlar"), SLHitPolish::ShouldSwitchTrack(nullptr, A));
	TestTrue(TEXT("farklı parçaya geçer"), SLHitPolish::ShouldSwitchTrack(A, B));
	TestFalse(TEXT("aynı parça baştan başlamaz"), SLHitPolish::ShouldSwitchTrack(A, A));
	TestFalse(TEXT("parça yoksa susmaz, değişmez"), SLHitPolish::ShouldSwitchTrack(A, nullptr));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishBloodNotSparks, "SoulsLike.Combat.HitPolish.EnemyBleedsNoSparks",
	SLHitPolishTestHelpers::HitPolishTestFlags)
bool FSLHitPolishBloodNotSparks::RunTest(const FString& Parameters)
{
	// Düşmana (bossa) değen kesik et: kan çıkar, kılıç çarpma kıvılcımı çıkmaz
	TestFalse(TEXT("düşmana et vuruşu: kıvılcım yok"), SLHitPolish::PlaysImpactSparks(ESLHitResult::Hit, /*bVictimIsPlayer*/ false));
	TestFalse(TEXT("düşmanı devirme: kıvılcım yok"), SLHitPolish::PlaysImpactSparks(ESLHitResult::Knockdown, false));
	// Oyuncuya değen kesik eskisi gibi
	TestTrue(TEXT("oyuncuya vuruş: çarpma efekti"), SLHitPolish::PlaysImpactSparks(ESLHitResult::Hit, true));
	// Kan bossta görünür büyüklükte
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	TestTrue(FString::Printf(TEXT("düşman kanı belirgin (%.2f)"), Feel->BloodScale * Feel->EnemyBloodScale), Feel->BloodScale * Feel->EnemyBloodScale >= 0.9f);
	return true;
}

#endif
