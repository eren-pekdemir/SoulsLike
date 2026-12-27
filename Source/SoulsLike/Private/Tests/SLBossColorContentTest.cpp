// Boss içeriği tasarıma uyuyor mu: yeni skiller ve renkleri, dizi renkleri, kısa açılışlar.

#include "Abilities/SLMeleeAttackAbility.h"
#include "AI/SLEnemyBrainComponent.h"
#include "AI/SLEnemyPersonality.h"
#include "AI/SLMoveSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimMontage.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "Animation/SLAnimNotify_GameplayEvent.h"
#include "Characters/SLEnemyCharacter.h"
#include "Misc/AutomationTest.h"
#include "SLGameplayTags.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLBossColorContentHelpers
{
	constexpr EAutomationTestFlags ContentTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	const USLMeleeAttackAbility* LoadBossAbility(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/SoulsLike/Enemies/EnemyAbility/%s.%s_C"), Name, Name);
		const UClass* Class = LoadClass<USLMeleeAttackAbility>(nullptr, *Path);
		return Class ? Class->GetDefaultObject<USLMeleeAttackAbility>() : nullptr;
	}

	int32 CountTraceWindows(const UAnimMontage* Montage)
	{
		int32 Count = 0;
		for (const FAnimNotifyEvent& Notify : Montage ? Montage->Notifies : TArray<FAnimNotifyEvent>())
		{
			Count += Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>();
		}
		return Count;
	}

	bool HasFlashEvent(const UAnimMontage* Montage)
	{
		for (const FAnimNotifyEvent& Notify : Montage ? Montage->Notifies : TArray<FAnimNotifyEvent>())
		{
			const USLAnimNotify_GameplayEvent* Event = Cast<USLAnimNotify_GameplayEvent>(Notify.Notify);
			if (Event && Event->EventTag == SLGameplayTags::Event_Attack_Flash) return true;
		}
		return false;
	}

	template <typename T>
	T* ReadBrainProperty(const USLEnemyBrainComponent* Brain, const TCHAR* Name)
	{
		const FObjectPropertyBase* Prop = Brain ? FindFProperty<FObjectPropertyBase>(Brain->GetClass(), Name) : nullptr;
		return Prop ? Cast<T>(Prop->GetObjectPropertyValue_InContainer(Brain)) : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossColorsMatchDesign, "SoulsLike.Boss.Abilities.ColorsMatchDesign",
	SLBossColorContentHelpers::ContentTestFlags)
bool FSLBossColorsMatchDesign::RunTest(const FString& Parameters)
{
	using namespace SLBossColorContentHelpers;

	struct FExpected { const TCHAR* Name; ESLAttackColor Color; bool bSlowMo; };
	for (const FExpected& E : { FExpected{ TEXT("GA_Boss_Skill6"), ESLAttackColor::Blue, true },
		FExpected{ TEXT("GA_Boss_Skill9"), ESLAttackColor::Blue, false },
		FExpected{ TEXT("GA_Boss_Skill11"), ESLAttackColor::Red, false } })
	{
		const USLMeleeAttackAbility* Ability = LoadBossAbility(E.Name);
		if (!TestNotNull(E.Name, Ability)) continue;
		TestTrue(FString::Printf(TEXT("%s rengi"), E.Name), Ability->AttackColor == E.Color);
		TestEqual(FString::Printf(TEXT("%s ağır çekim"), E.Name), Ability->bFlashSlowMo, E.bSlowMo);
		const UAnimMontage* Montage = Ability->GetSteps().IsEmpty() ? nullptr : Ability->GetSteps().Last().Montage.Get();
		TestTrue(FString::Printf(TEXT("%s iz penceresi"), E.Name), CountTraceWindows(Montage) >= 1);
		TestTrue(FString::Printf(TEXT("%s parlama işareti"), E.Name), HasFlashEvent(Montage));
	}

	// Sıradan saldırılar renksiz; havadan iniş rengini diziden alır
	for (const TCHAR* Name : { TEXT("GA_Enemy_1H_Light"), TEXT("GA_Enemy_1H_Heavy"), TEXT("GA_Boss_Light"), TEXT("GA_Boss_Heavy"), TEXT("GA_Boss_Flurry"),
		TEXT("GA_Boss_Iai"), TEXT("GA_Boss_AirSlam") })
	{
		const USLMeleeAttackAbility* Ability = LoadBossAbility(Name);
		if (TestNotNull(Name, Ability)) TestTrue(FString::Printf(TEXT("%s renksiz"), Name), Ability->AttackColor == ESLAttackColor::None);
	}
	// Havadan iniş parlamasını tepe anında kod verir (USLAirSlamAbility), montaj işareti gerekmez
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossMoveSetColors, "SoulsLike.Boss.MoveSet.ColorsAndPace",
	SLBossColorContentHelpers::ContentTestFlags)
bool FSLBossMoveSetColors::RunTest(const FString& Parameters)
{
	using namespace SLBossColorContentHelpers;

	FSLTestWorld World;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const ASLEnemyCharacter* Boss = BossClass ? World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
	const USLEnemyBrainComponent* Brain = Boss ? Boss->FindComponentByClass<USLEnemyBrainComponent>() : nullptr;
	const USLMoveSet* MoveSet = ReadBrainProperty<USLMoveSet>(Brain, TEXT("MoveSet"));
	if (!TestNotNull(TEXT("seri seti"), MoveSet)) return false;

	// Yeni skiller başlangıç yeteneklerinde
	for (const TCHAR* Name : { TEXT("GA_Boss_Skill6"), TEXT("GA_Boss_Skill9"), TEXT("GA_Boss_Skill11") })
	{
		const USLMeleeAttackAbility* Ability = LoadBossAbility(Name);
		TestTrue(FString::Printf(TEXT("%s verilmiş"), Name), Ability && Boss->GetStartupAbilities().Contains(Ability->GetClass()));
	}

	bool bSlamBlueAfterSwords = false;
	bool bSlamRedAlone = false;
	TSet<FString> UsedSkills;
	for (const FSLAttackString& String : MoveSet->Strings)
	{
		TestTrue(*FString::Printf(TEXT("%s kısa açılış"), *String.Name.ToString()), String.OpeningTime <= 0.3f + KINDA_SMALL_NUMBER);
		for (int32 i = 0; i < String.Links.Num(); ++i)
		{
			const FSLStringLink& Link = String.Links[i];
			const FString Name = GetNameSafe(Link.Ability.Get());
			UsedSkills.Add(Name);
			if (!Name.StartsWith(TEXT("GA_Boss_AirSlam"))) continue;
			const bool bAfterSwords = i > 0 && GetNameSafe(String.Links[i - 1].Ability.Get()).StartsWith(TEXT("GA_Boss_FlyingSwords"));
			bSlamBlueAfterSwords |= bAfterSwords && Link.bOverrideColor && Link.Color == ESLAttackColor::Blue;
			bSlamRedAlone |= String.Links.Num() == 1 && Link.bOverrideColor && Link.Color == ESLAttackColor::Red;
		}
	}
	TestTrue(TEXT("kılıçlardan sonra iniş mavi"), bSlamBlueAfterSwords);
	TestTrue(TEXT("tek başına iniş kırmızı"), bSlamRedAlone);
	for (const TCHAR* Name : { TEXT("GA_Boss_Skill6_C"), TEXT("GA_Boss_Skill9_C"), TEXT("GA_Boss_Skill11_C") })
	{
		TestTrue(FString::Printf(TEXT("%s bir dizide"), Name), UsedSkills.Contains(Name));
	}

	// Boş durmasın: saldırılar arası bekleme kısa
	for (const TCHAR* Prop : { TEXT("Personality"), TEXT("Personality2") })
	{
		const USLEnemyPersonality* Personality = ReadBrainProperty<USLEnemyPersonality>(Brain, Prop);
		if (TestNotNull(Prop, Personality))
		{
			TestTrue(FString::Printf(TEXT("%s bekleme <= 0,6 sn"), Prop), Personality->AttackInterval.Y <= 0.6f + KINDA_SMALL_NUMBER);
		}
	}
	return true;
}

#endif
