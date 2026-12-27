// Vuruş hissi paketi içeriği: kan/et sesi/kırılma sesi ayarları, boss müziği ve sersemlemesi, infaz montajları

#include "Abilities/SLFinisherAbility.h"
#include "Animation/AnimMontage.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Particles/ParticleSystem.h"
#include "Misc/AutomationTest.h"
#include "Sound/SoundBase.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLHitPolishContentTestHelpers
{
	constexpr EAutomationTestFlags HitPolishContentTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	const TCHAR* SwordsmanPath = TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C");
	const TCHAR* FinisherPath = TEXT("/Game/SoulsLike/GAS/Ability/GA_Finisher.GA_Finisher_C");

	template <typename T>
	const T* PropertyValue(const UObject* Object, const TCHAR* Name)
	{
		const FProperty* Prop = Object ? FindFProperty<FProperty>(Object->GetClass(), Name) : nullptr;
		return Prop ? Prop->ContainerPtrToValuePtr<T>(Object) : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishSettingsContent, "SoulsLike.Content.HitPolish.SettingsAssets",
	SLHitPolishContentTestHelpers::HitPolishContentTestFlags)
bool FSLHitPolishSettingsContent::RunTest(const FString& Parameters)
{
	const USLCombatFeelSettings* S = GetDefault<USLCombatFeelSettings>();
	TestTrue(TEXT("et sesi katmanı en az 2 ses"), S->HitFleshSounds.Num() >= 2);
	for (const TSoftObjectPtr<USoundBase>& Sound : S->HitFleshSounds)
	{
		TestNotNull(*FString::Printf(TEXT("et sesi yüklenir: %s"), *Sound.ToString()), Sound.LoadSynchronous());
	}
	TestNotNull(TEXT("kan efekti"), S->BloodEffect.LoadSynchronous());
	TestNotNull(TEXT("Sha Chi kırılma sesi"), S->ShaChiBreakSound.LoadSynchronous());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishBossContent, "SoulsLike.Content.HitPolish.SwordsmanMusicAndBreak",
	SLHitPolishContentTestHelpers::HitPolishContentTestFlags)
bool FSLHitPolishBossContent::RunTest(const FString& Parameters)
{
	using namespace SLHitPolishContentTestHelpers;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, SwordsmanPath);
	if (!TestNotNull(TEXT("Swordsman BP"), BossClass)) return false;
	const UObject* Boss = BossClass->GetDefaultObject();

	const TArray<TSoftObjectPtr<USoundBase>>* Music = PropertyValue<TArray<TSoftObjectPtr<USoundBase>>>(Boss, TEXT("PhaseMusic"));
	if (TestNotNull(TEXT("PhaseMusic alanı"), Music) && TestEqual(TEXT("iki faz parçası"), Music->Num(), 2))
	{
		const USoundBase* Phase1 = (*Music)[0].LoadSynchronous();
		const USoundBase* Phase2 = (*Music)[1].LoadSynchronous();
		TestTrue(TEXT("faz parçaları yüklenir ve farklı"), Phase1 && Phase2 && Phase1 != Phase2);
		TestTrue(TEXT("faz 1 döngüsü uzun (döngü)"), Phase1 && Phase1->GetDuration() > 60.f);
		TestTrue(TEXT("faz 2 döngüsü uzun (döngü)"), Phase2 && Phase2->GetDuration() > 60.f);
	}
	const TSoftObjectPtr<USoundBase>* Stinger = PropertyValue<TSoftObjectPtr<USoundBase>>(Boss, TEXT("DefeatStinger"));
	TestTrue(TEXT("zafer vurgusu"), Stinger && Stinger->LoadSynchronous() != nullptr);

	const TObjectPtr<UAnimMontage>* Exhaust = PropertyValue<TObjectPtr<UAnimMontage>>(Boss, TEXT("ExhaustMontage"));
	const UAnimMontage* ExhaustMontage = Exhaust ? Exhaust->Get() : nullptr;
	if (TestNotNull(TEXT("kırılma sersemlemesi montajı"), ExhaustMontage))
	{
		const float Length = ExhaustMontage->GetPlayLength();
		// Baştaki boş duruş kesildi (kırılma anında tepki verir); sersemleme süresini tükenme zamanlayıcısı tutar
		TestTrue(*FString::Printf(TEXT("sersemleme animasyonu 1,5-3 sn (%.2f)"), Length), Length >= 1.5f && Length <= 3.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHitPolishExecutionContent, "SoulsLike.Content.HitPolish.ExecutionMontages",
	SLHitPolishContentTestHelpers::HitPolishContentTestFlags)
bool FSLHitPolishExecutionContent::RunTest(const FString& Parameters)
{
	using namespace SLHitPolishContentTestHelpers;
	UClass* FinisherClass = LoadClass<USLFinisherAbility>(nullptr, FinisherPath);
	if (!TestNotNull(TEXT("GA_Finisher"), FinisherClass)) return false;
	const TArray<FSLFinisherEntry>* Entries = PropertyValue<TArray<FSLFinisherEntry>>(FinisherClass->GetDefaultObject(), TEXT("Finishers"));
	if (!TestNotNull(TEXT("Finishers alanı"), Entries)) return false;

	int32 WithBossVictim = 0;
	for (const FSLFinisherEntry& Entry : *Entries)
	{
		if (Entry.Pose != ESLFinisherPose::Standing || !Entry.BossVictimMontage) continue;
		++WithBossVictim;
		const FString Name = Entry.BossVictimMontage->GetName();
		TestFalse(*FString::Printf(TEXT("%s: ölmeyen versiyon"), *Name), Name.Contains(TEXT("Die")));
		TestTrue(*FString::Printf(TEXT("%s: otomatik biter (boss kalkar)"), *Name), Entry.BossVictimMontage->bEnableAutoBlendOut);
	}
	TestTrue(TEXT("en az 3 ayakta infaz boss montajlı"), WithBossVictim >= 3);
	return true;
}

#endif
