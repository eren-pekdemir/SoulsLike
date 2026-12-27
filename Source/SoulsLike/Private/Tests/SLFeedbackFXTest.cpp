// Kıvılcım ve ses katmanları (spec 2026-12-03 combat sparks and sound).

#include "Combat/SLFeedbackFX.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLVoiceSet.h"
#include "Characters/SLEnemyCharacter.h"
#include "Abilities/SLSkillAbility.h"
#include "NiagaraSystem.h"
#include "AI/SLEnemyBrainComponent.h"
#include "AI/SLMoveSet.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Sound/SoundBase.h"
#include "UObject/UObjectGlobals.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackPickEmpty, "SoulsLike.Feedback.Pick.EmptyIsNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackPickEmpty::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("liste boşsa seçim yok"), SLFeedbackFX::PickNoRepeat(0, INDEX_NONE, 0), (int32)INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackPickSingle, "SoulsLike.Feedback.Pick.SingleSoundStillPlays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackPickSingle::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("tek ses hep çalar"), SLFeedbackFX::PickNoRepeat(1, 0, 0), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackPickNoRepeat, "SoulsLike.Feedback.Pick.NeverRepeats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackPickNoRepeat::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("son çalan atlanır"), SLFeedbackFX::PickNoRepeat(3, 1, 1), 2);
	TestEqual(TEXT("sondan başa sarar"), SLFeedbackFX::PickNoRepeat(3, 2, 2), 0);
	TestEqual(TEXT("farklıysa olduğu gibi"), SLFeedbackFX::PickNoRepeat(3, 1, 0), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackGroundRule, "SoulsLike.Feedback.Ground.BossHeavy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackGroundRule::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("boss ağır saldırı"), SLFeedbackFX::ShouldPlayHeavyGround(true, false, ESLAttackType::Heavy));
	TestFalse(TEXT("boss hafif saldırı"), SLFeedbackFX::ShouldPlayHeavyGround(true, false, ESLAttackType::Light));
	TestFalse(TEXT("sıradan düşman ağır saldırı"), SLFeedbackFX::ShouldPlayHeavyGround(false, false, ESLAttackType::Heavy));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackSpawnNull, "SoulsLike.Feedback.Spawn.NullEffectIsSafe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackSpawnNull::RunTest(const FString& Parameters)
{
	TestNull(TEXT("boş efekt çökmeden atlanır"),
		SLFeedbackFX::SpawnAt(nullptr, nullptr, FVector::ZeroVector, FRotator::ZeroRotator, 1.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackVoiceNoSet, "SoulsLike.Feedback.Voice.NoSetUsesGlobal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackVoiceNoSet::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Global = GetDefault<USLCombatFeelSettings>();
	TestTrue(TEXT("set yoksa genel liste"), &SLFeedbackFX::ResolveVoice(nullptr, ESLVoice::Pain, Global) == &Global->PainVoiceSounds);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackVoiceSetWins, "SoulsLike.Feedback.Voice.SetWins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackVoiceSetWins::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Global = GetDefault<USLCombatFeelSettings>();
	USLVoiceSet* Set = NewObject<USLVoiceSet>();
	Set->Attack.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Test/S_Attack.S_Attack"))));
	TestTrue(TEXT("düşmanın kendi sesi"), &SLFeedbackFX::ResolveVoice(Set, ESLVoice::Attack, Global) == &Set->Attack);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackVoiceFallback, "SoulsLike.Feedback.Voice.EmptyCategoryFallsBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackVoiceFallback::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* Global = GetDefault<USLCombatFeelSettings>();
	USLVoiceSet* Set = NewObject<USLVoiceSet>();
	Set->Attack.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Test/S_Attack.S_Attack"))));
	TestTrue(TEXT("boş tür genel listeye düşer"), &SLFeedbackFX::ResolveVoice(Set, ESLVoice::Death, Global) == &Global->DeathVoiceSounds);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackLayersAssigned, "SoulsLike.Feedback.Settings.LayersAssigned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackLayersAssigned::RunTest(const FString& Parameters)
{
	// Oyunda denendi (03.12): METALLIC kılıç sesi değil, halka ve yer çatlağı kötü durdu -> kapalı
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	TestTrue(TEXT("parry halkası kapalı"), Feel->ParryRingEffect.IsNull());
	TestTrue(TEXT("boss yer efekti kapalı"), Feel->BossHeavyGroundEffect.IsNull());
	TestTrue(TEXT("parry çınlaması yok (SC_Parry yeter)"), Feel->ParryClangSounds.IsEmpty());
	TestTrue(TEXT("blok çınlaması yok (SC_Block yeter)"), Feel->BlockClangSounds.IsEmpty());
	TestTrue(TEXT("vuruş efekti eski NS_SpeedHit"), Feel->HitImpactEffect.ToString().Contains(TEXT("NS_SpeedHit")));
	TestTrue(TEXT("parry kıvılcımı eski NS_Strong_Spark"), Feel->ParrySpark.ToString().Contains(TEXT("NS_Strong_Spark")));
	TestFalse(TEXT("genel efor sesi var"), Feel->AttackVoiceSounds.IsEmpty());
	TestFalse(TEXT("genel acı sesi var"), Feel->PainVoiceSounds.IsEmpty());
	TestFalse(TEXT("genel ölüm sesi var"), Feel->DeathVoiceSounds.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackBossContent, "SoulsLike.Feedback.Content.BossVoiceAndIai",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackBossContent::RunTest(const FString& Parameters)
{
	const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	if (!TestNotNull(TEXT("boss sınıfı"), BossClass)) return false;
	const USLVoiceSet* Voice = BossClass->GetDefaultObject<ASLEnemyCharacter>()->GetVoiceSet();
	if (!TestNotNull(TEXT("boss'un ses seti var"), Voice)) return false;
	TestEqual(TEXT("ses seti DA_Voice_Boss"), Voice->GetName(), FString(TEXT("DA_Voice_Boss")));
	TestFalse(TEXT("boss efor sesi"), Voice->Attack.IsEmpty());
	TestFalse(TEXT("boss acı sesi"), Voice->Pain.IsEmpty());
	TestFalse(TEXT("boss ölüm sesi"), Voice->Death.IsEmpty());

	const UClass* IaiClass = LoadClass<USLSkillAbility>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Iai.GA_Boss_Iai_C"));
	if (!TestNotNull(TEXT("Iai sınıfı"), IaiClass)) return false;
	const UNiagaraSystem* Slash = IaiClass->GetDefaultObject<USLSkillAbility>()->GetSkillSlashEffect();
	TestEqual(TEXT("Iai kesiği kırmızı (NS_Demon_Slash)"), Slash ? Slash->GetName() : FString(), FString(TEXT("NS_Demon_Slash")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackFlashEnvelope, "SoulsLike.Feedback.Telegraph.FlashEnvelope",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackFlashEnvelope::RunTest(const FString& Parameters)
{
	// Parlama hızlı yanar (sürenin %20'si), sonra söner
	TestEqual(TEXT("başlamadan görünmez"), SLFeedbackFX::FlashAlpha(-0.1f, 0.4f), 0.f);
	TestEqual(TEXT("başta sönük"), SLFeedbackFX::FlashAlpha(0.f, 0.4f), 0.f);
	TestEqual(TEXT("%20'de tam parlak"), SLFeedbackFX::FlashAlpha(0.08f, 0.4f), 1.f, 0.001f);
	TestEqual(TEXT("sönerken yarı"), SLFeedbackFX::FlashAlpha(0.24f, 0.4f), 0.5f, 0.001f);
	TestEqual(TEXT("bitince görünmez"), SLFeedbackFX::FlashAlpha(0.4f, 0.4f), 0.f, 0.001f);
	TestEqual(TEXT("süre yoksa görünmez"), SLFeedbackFX::FlashAlpha(0.1f, 0.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackTelegraphSettings, "SoulsLike.Feedback.Telegraph.ColouredFlashAssigned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackTelegraphSettings::RunTest(const FString& Parameters)
{
	// Renk koddan verilir: kılıç ucunda yıldız + gövdede aynı renkte parlama (PBZ gibi okunur)
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	TestNotNull(TEXT("yıldız malzemesi yükleniyor"), Feel->TelegraphFlashMaterial.LoadSynchronous());
	TestNotNull(TEXT("gövde parlama malzemesi yükleniyor"), Feel->TelegraphOverlayMaterial.LoadSynchronous());
	TestTrue(TEXT("renksiz eski parıltı kapalı"), Feel->TelegraphGlint.IsNull());
	TestTrue(TEXT("yıldız görünür büyüklükte"), Feel->TelegraphFlashSize >= 40.f);
	TestTrue(TEXT("mavi ve kırmızı ayrı"), !Feel->GlintParryableColor.Equals(Feel->GlintUnparryableColor));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackBossLongStrings, "SoulsLike.Feedback.Content.BossStringsAreLong",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackBossLongStrings::RunTest(const FString& Parameters)
{
	const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	if (!TestNotNull(TEXT("boss sınıfı"), BossClass)) return false;
	const USLEnemyBrainComponent* Brain = BossClass->GetDefaultObject<ASLEnemyCharacter>()->GetBrain();
	const USLMoveSet* MoveSet = Brain ? Brain->GetMoveSet() : nullptr;
	if (!TestNotNull(TEXT("boss serileri"), MoveSet)) return false;

	// 3-4 vuruşta durmasın: en az üç seri 7+ vuruş
	int32 LongStrings = 0;
	for (const FSLAttackString& String : MoveSet->Strings)
	{
		int32 Hits = 0;
		for (const FSLStringLink& Link : String.Links) Hits += Link.ComboSteps;
		if (Hits >= 7) ++LongStrings;
	}
	TestTrue(*FString::Printf(TEXT("7+ vuruşluk seri sayısı %d >= 3"), LongStrings), LongStrings >= 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackOneShots, "SoulsLike.Feedback.Content.ImpactEffectsEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackOneShots::RunTest(const FString& Parameters)
{
	// Çarpma anında bir kez doğan efektler bitmeli: döngülü (iz) efekt orada sonsuza dek yanar
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	const TPair<const TCHAR*, const TSoftObjectPtr<UFXSystemAsset>*> OneShots[] = {
		{ TEXT("parry kıvılcımı"), &Feel->ParrySpark },
		{ TEXT("parry halkası"), &Feel->ParryRingEffect },
		{ TEXT("vuruş efekti"), &Feel->HitImpactEffect },
		{ TEXT("boss ağır yer efekti"), &Feel->BossHeavyGroundEffect },
		{ TEXT("kan efekti"), &Feel->BloodEffect },
	};
	for (const auto& [Name, Effect] : OneShots)
	{
		const UFXSystemAsset* Asset = Effect->LoadSynchronous();
		if (!Asset) continue;
		TestFalse(*FString::Printf(TEXT("%s biter (%s)"), Name, *Asset->GetName()), SLFeedbackFX::IsLoopingEffect(Asset));
	}
	TestTrue(TEXT("parry kıvılcımı seçili"), !Feel->ParrySpark.IsNull());

	// GCN_Parry ve GCN_Block bunları "Auto Destroy" ile doğurur: döngülüyse hiç bitmez, yok edilmez
	for (const TCHAR* Path : { TEXT("/Game/Realistic_Starter_VFX_Pack_Vol2/Particles/Sparks/P_Sparks_C.P_Sparks_C"),
		TEXT("/Game/Realistic_Starter_VFX_Pack_Vol2/Particles/Sparks/P_Sparks_B.P_Sparks_B") })
	{
		const UFXSystemAsset* Cue = LoadObject<UFXSystemAsset>(nullptr, Path);
		if (!TestNotNull(Path, Cue)) continue;
		TestFalse(*FString::Printf(TEXT("cue kıvılcımı biter (%s)"), *Cue->GetName()), SLFeedbackFX::IsLoopingEffect(Cue));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFeedbackKeptSurvivesGC, "SoulsLike.Feedback.Load.KeptAssetsSurviveGC",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFeedbackKeptSurvivesGC::RunTest(const FString& Parameters)
{
	// Galeride vuruş sesleri ve efektleri her kullanımdan sonra atılıp diskten yeniden yükleniyordu (takılma)
	const TSoftObjectPtr<USoundBase> Sound(FSoftObjectPath(TEXT("/Game/SoulsLike/Audio/Block/SC_Block.SC_Block")));
	USoundBase* Loaded = SLFeedbackFX::LoadKept(Sound);
	if (!TestNotNull(TEXT("ses yüklendi"), Loaded)) return false;
	TestTrue(TEXT("bellekte tutuluyor"), SLFeedbackFX::IsKept(Loaded));

	CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
	TestNotNull(TEXT("çöp toplamadan sonra da yüklü"), Sound.Get());
	TestFalse(TEXT("null güvenli"), SLFeedbackFX::IsKept(nullptr));
	return true;
}

#endif
