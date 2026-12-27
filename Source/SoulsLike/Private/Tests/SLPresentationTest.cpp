// Sunum cilası: boss giriş sahnesi, yönlü vurulma çeşitliliği, kilitli yürüyüşte ayak kaymaması,
// boss 2. fazı (aura + hız), zafer anı, adım sesi ve ortam müziği.

#include "AI/SLEnemyBrainComponent.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "Animation/AnimMontage.h"
#include "Animation/BlendSpace.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "Combat/SLCinematics.h"
#include "Combat/SLCinematicSubsystem.h"
#include "Combat/SLPresentationSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLPresentationTestHelpers
{
	constexpr EAutomationTestFlags PresentationTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const TCHAR* PresentationBossPath = TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C");
	const TCHAR* PresentationPlayerPath = TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C");

	template <typename T>
	const T* PresentationProperty(const UObject* Object, const TCHAR* Name)
	{
		const FProperty* Prop = Object ? FindFProperty<FProperty>(Object->GetClass(), Name) : nullptr;
		return Prop ? Prop->ContainerPtrToValuePtr<T>(Object) : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBannerAlpha, "SoulsLike.Presentation.BannerFadesInAndOut",
	SLPresentationTestHelpers::PresentationTestFlags)
bool FSLBannerAlpha::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("başta görünmez"), SLCinematics::BannerAlpha(0.f, 3.f, 0.5f), 0.f, 0.01f);
	TestEqual(TEXT("ortada tam"), SLCinematics::BannerAlpha(1.5f, 3.f, 0.5f), 1.f, 0.01f);
	TestEqual(TEXT("yarım girişte yarım"), SLCinematics::BannerAlpha(0.25f, 3.f, 0.5f), 0.5f, 0.01f);
	TestEqual(TEXT("bitince görünmez"), SLCinematics::BannerAlpha(3.2f, 3.f, 0.5f), 0.f, 0.01f);
	TestEqual(TEXT("başlamadan görünmez"), SLCinematics::BannerAlpha(-1.f, 3.f, 0.5f), 0.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLIntroCamera, "SoulsLike.Presentation.IntroCameraFacesBoss",
	SLPresentationTestHelpers::PresentationTestFlags)
bool FSLIntroCamera::RunTest(const FString& Parameters)
{
	// Boss orijinde +X'e bakıyor: kamera önünde, biraz yanda, alçaktan; zamanla yaklaşır
	const FVector Feet(0.f, 0.f, 0.f);
	const FVector Forward(1.f, 0.f, 0.f);
	const FVector Start = SLCinematics::IntroCameraLocation(Feet, Forward, 400.f, 120.f, 20.f, 150.f, 0.f);
	const FVector End = SLCinematics::IntroCameraLocation(Feet, Forward, 400.f, 120.f, 20.f, 150.f, 1.f);
	TestTrue(FString::Printf(TEXT("bossun önünde (x %.0f)"), Start.X), Start.X > 300.f);
	TestTrue(FString::Printf(TEXT("biraz yanda (y %.0f)"), Start.Y), FMath::Abs(Start.Y) > 50.f);
	TestEqual(TEXT("göz hizası"), static_cast<float>(Start.Z), 120.f, 0.01f);
	TestEqual(TEXT("başta uzaklık"), static_cast<float>(FVector::Dist2D(Start, Feet)), 400.f, 0.5f);
	TestEqual(TEXT("sonda yaklaşmış"), static_cast<float>(FVector::Dist2D(End, Feet)), 250.f, 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFootstepCadence, "SoulsLike.Presentation.FootstepCadence",
	SLPresentationTestHelpers::PresentationTestFlags)
bool FSLFootstepCadence::RunTest(const FString& Parameters)
{
	// Adım boyu animasyonların temposundan: yürüme ~88 cm, koşu ~165 cm
	TestEqual(TEXT("yürüme adımı"), SLCinematics::FootstepStride(164.f), 88.f, 2.f);
	TestEqual(TEXT("koşu adımı"), SLCinematics::FootstepStride(493.f), 165.f, 2.f);
	TestTrue(TEXT("koşu adımı daha uzun"), SLCinematics::FootstepStride(400.f) > SLCinematics::FootstepStride(200.f));

	// 1 sn koşu (493 cm/sn, 165 cm adım): 2-3 adım; dururken hiç
	float Travelled = 0.f;
	int32 Steps = 0;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Steps += SLCinematics::AdvanceFootstep(Travelled, 493.f, 1.f / 60.f, 165.f) ? 1 : 0;
	}
	TestTrue(FString::Printf(TEXT("koşuda 1 sn'de 2-3 adım (%d)"), Steps), Steps >= 2 && Steps <= 3);
	int32 IdleSteps = 0;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		IdleSteps += SLCinematics::AdvanceFootstep(Travelled, 0.f, 1.f / 60.f, 165.f) ? 1 : 0;
	}
	TestEqual(TEXT("dururken adım yok"), IdleSteps, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossIntroAndDefeat, "SoulsLike.Presentation.BossIntroAndDefeat",
	SLPresentationTestHelpers::PresentationTestFlags)
bool FSLBossIntroAndDefeat::RunTest(const FString& Parameters)
{
	using namespace SLPresentationTestHelpers;
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, PresentationBossPath);
	UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, PresentationPlayerPath);
	if (!TestTrue(TEXT("sınıflar"), BossClass && PlayerClass)) return false;
	ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	ASLPlayerCharacter* Player = World.Get()->SpawnActor<ASLPlayerCharacter>(PlayerClass, FVector(600, 0, 100), FRotator(0, 180, 0), Params);
	if (!TestTrue(TEXT("boss ve oyuncu"), Boss && Player)) return false;
	Boss->GetMesh()->InitAnim(true);

	TestTrue(TEXT("bossun giriş montajı var"), Boss->GetIntroMontage() != nullptr);
	TestFalse(TEXT("bossun unvanı var"), Boss->GetBossSubtitle().IsEmpty());

	USLCinematicSubsystem* Cinematics = World.Get()->GetSubsystem<USLCinematicSubsystem>();
	if (!TestNotNull(TEXT("sinematik sistemi"), Cinematics)) return false;
	const USLPresentationSettings* Settings = GetDefault<USLPresentationSettings>();

	TestTrue(TEXT("giriş başlar"), Cinematics->PlayBossIntro(Boss, Player));
	TestTrue(TEXT("giriş sürüyor"), Cinematics->IsIntroPlaying());
	TestFalse(TEXT("ikinci kez başlamaz"), Cinematics->PlayBossIntro(Boss, Player));

	World.Advance(Settings->IntroBannerDelay + Settings->BannerFadeTime + 0.1f);
	FText Title, Subtitle;
	float Alpha = 0.f;
	TestTrue(TEXT("ad kartı görünüyor"), Cinematics->GetBanner(Title, Subtitle, Alpha) && Alpha > 0.5f);
	TestTrue(TEXT("kartta bossun adı"), Title.EqualTo(Boss->GetBossName()));

	World.Advance(Settings->IntroDuration);
	TestFalse(TEXT("giriş bitti"), Cinematics->IsIntroPlaying());
	TestFalse(TEXT("ölünce bir daha giriş yok"), Cinematics->PlayBossIntro(Boss, Player));

	// Zafer: ağır çekim ve "yenildi" kartı
	Cinematics->PlayBossDefeat(Boss);
	TestTrue(TEXT("ağır çekim"), UGameplayStatics::GetGlobalTimeDilation(World.Get()) < 0.5f);
	World.Advance(Settings->DefeatBannerDelay + Settings->BannerFadeTime + 0.2f);   // zamanlayıcı yavaşlamış zamanda; gerçek saniye
	TestTrue(TEXT("zafer kartı görünüyor"), Cinematics->GetBanner(Title, Subtitle, Alpha) && Alpha > 0.f);
	TestTrue(TEXT("zafer kartında bossun adı"), Title.EqualTo(Boss->GetBossName()));
	UGameplayStatics::SetGlobalTimeDilation(World.Get(), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossPhase2Faster, "SoulsLike.Presentation.BossPhase2Faster",
	SLPresentationTestHelpers::PresentationTestFlags)
bool FSLBossPhase2Faster::RunTest(const FString& Parameters)
{
	using namespace SLPresentationTestHelpers;
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, PresentationBossPath);
	if (!TestNotNull(TEXT("boss sınıfı"), BossClass)) return false;
	ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("boss"), Boss)) return false;

	TestEqual(TEXT("1. fazda normal hız"), Boss->GetAttackRateScale(), 1.f, 0.001f);
	Boss->GetBrain()->SetPhase(2);
	TestTrue(FString::Printf(TEXT("2. fazda daha hızlı (%.2f)"), Boss->GetAttackRateScale()), Boss->GetAttackRateScale() >= 1.08f);

	// Faz geçişinde gövdeye aura da gelir
	const UClass* ShiftClass = LoadClass<UGameplayAbility>(nullptr, TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_PhaseShift.GA_Boss_PhaseShift_C"));
	const UObject* Shift = ShiftClass ? ShiftClass->GetDefaultObject() : nullptr;
	const TObjectPtr<UObject>* BodyAura = PresentationProperty<TObjectPtr<UObject>>(Shift, TEXT("BodyAura"));
	TestTrue(TEXT("faz geçişinde gövde aurası"), BodyAura && *BodyAura);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitReactVariety, "SoulsLike.Presentation.HitReactVariety",
	SLPresentationTestHelpers::PresentationTestFlags)
bool FSLHitReactVariety::RunTest(const FString& Parameters)
{
	using namespace SLPresentationTestHelpers;
	const UClass* Class = LoadClass<UGameplayAbility>(nullptr, TEXT("/Game/SoulsLike/GAS/Ability/GA_HitReact.GA_HitReact_C"));
	const UObject* HitReact = Class ? Class->GetDefaultObject() : nullptr;
	if (!TestNotNull(TEXT("GA_HitReact"), HitReact)) return false;
	for (const TCHAR* Name : { TEXT("FrontMontages"), TEXT("BackMontages"), TEXT("LeftMontages"), TEXT("RightMontages") })
	{
		const TArray<TObjectPtr<UAnimMontage>>* List = PresentationProperty<TArray<TObjectPtr<UAnimMontage>>>(HitReact, Name);
		TestTrue(*FString::Printf(TEXT("%s en az 2 çeşit (%d)"), Name, List ? List->Num() : 0), List && List->Num() >= 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLStrafeNoSliding, "SoulsLike.Presentation.StrafeSpeedMatchesAnims",
	SLPresentationTestHelpers::PresentationTestFlags)
bool FSLStrafeNoSliding::RunTest(const FString& Parameters)
{
	// Kilitli yürüyüş: her yöndeki koşu örneğinin hızı, karakterin o yöndeki hızıyla aynı (ayak kaymaz)
	const UBlendSpace* Strafe = LoadObject<UBlendSpace>(nullptr, TEXT("/Game/SoulsLike/Animations/OneHand/BS_1H_Strafe_8Dir.BS_1H_Strafe_8Dir"));
	if (!TestNotNull(TEXT("BS_1H_Strafe_8Dir"), Strafe)) return false;
	int32 RunSamples = 0;
	for (const FBlendSample& Sample : Strafe->GetBlendSamples())
	{
		if (Sample.SampleValue.Y < 250.f) continue;   // yürüme/duruş örnekleri
		++RunSamples;
		const float Angle = FMath::Abs(static_cast<float>(Sample.SampleValue.X));
		const float Speed = ASLPlayerCharacter::StrafeSpeedForDirection(Angle);
		TestEqual(*FString::Printf(TEXT("%.0f derece: karakter %.0f, animasyon %.0f"), Angle, Speed, Sample.SampleValue.Y),
			Speed, static_cast<float>(Sample.SampleValue.Y), static_cast<float>(Sample.SampleValue.Y) * 0.05f);
	}
	TestTrue(TEXT("koşu örnekleri var"), RunSamples >= 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLPresentationSounds, "SoulsLike.Presentation.SoundsAssigned",
	SLPresentationTestHelpers::PresentationTestFlags)
bool FSLPresentationSounds::RunTest(const FString& Parameters)
{
	const USLPresentationSettings* Settings = GetDefault<USLPresentationSettings>();
	TestTrue(TEXT("adım sesleri"), Settings->FootstepSounds.Num() >= 3);
	for (const TSoftObjectPtr<USoundBase>& Sound : Settings->FootstepSounds)
	{
		TestNotNull(*FString::Printf(TEXT("adım sesi yüklenir: %s"), *Sound.ToString()), Sound.LoadSynchronous());
	}
	TestNotNull(TEXT("kılıç çekme sesi"), Settings->IntroDrawSound.LoadSynchronous());
	TestNotNull(TEXT("ortam müziği"), Settings->AmbientMusic.LoadSynchronous());
	return true;
}

#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossIntroOffForPlaytest, "SoulsLike.Presentation.BossIntroOffForPlaytest",
	SLPresentationTestHelpers::PresentationTestFlags)
bool FSLBossIntroOffForPlaytest::RunTest(const FString& Parameters)
{
	// Deneme sürecinde giriş sahnesi kapalı (DefaultGame.ini); vitrin videosu için tekrar açılır
	TestFalse(TEXT("boss girişi şimdilik kapalı"), GetDefault<USLPresentationSettings>()->bPlayBossIntro);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLShaChiBreakReactsAtOnce, "SoulsLike.Presentation.ShaChiBreakReactsAtOnce",
	SLPresentationTestHelpers::PresentationTestFlags)
bool FSLShaChiBreakReactsAtOnce::RunTest(const FString& Parameters)
{
	// AS_Boss_ShaChiBreak'in ilk ~0.7 sn'si kıpırtısız (ölçüldü: baş/pelvis 0.7'ye kadar sabit).
	// Montaj oradan başlamalı: kırılma anında boss hemen sarsılsın, yoksa kırıldığı anlaşılmıyor
	constexpr float StillUntil = 0.6f;
	const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Animations/Boss/AM_Boss_ShaChiBreak.AM_Boss_ShaChiBreak"));
	if (!TestNotNull(TEXT("kırılma montajı"), Montage)) return false;
	if (!TestTrue(TEXT("bir parça var"), Montage->SlotAnimTracks.Num() > 0 && Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.Num() > 0)) return false;
	const FAnimSegment& Segment = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
	TestTrue(FString::Printf(TEXT("boş baş kesildi (klip %.2f'den başlıyor)"), Segment.AnimStartTime), Segment.AnimStartTime >= StillUntil);
	TestTrue(FString::Printf(TEXT("montaj boyu kısaldı (%.2f)"), Montage->GetPlayLength()), Montage->GetPlayLength() <= 2.5f - StillUntil + 0.01f);
	return true;
}
