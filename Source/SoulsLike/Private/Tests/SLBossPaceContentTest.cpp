// Boss temposu tasarıma uyuyor mu: hızlı montajlar, kısa nefesler, art arda ağır yok, çoğu skill.

#include "Abilities/SLMeleeAttackAbility.h"
#include "Abilities/SLRetreatHopAbility.h"
#include "AI/SLEnemyBrainComponent.h"
#include "AI/SLEnemyPersonality.h"
#include "AI/SLMoveSet.h"
#include "Characters/SLEnemyCharacter.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLBossPaceContentHelpers
{
	constexpr EAutomationTestFlags PaceTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	// Düz vuruş (sıradan hafif/ağır kombo) dışındaki her şey skill sayılır
	bool IsPlainAttack(const USLMeleeAttackAbility* Ability)
	{
		const FString Name = Ability ? Ability->GetClass()->GetName() : FString();
		return Name.Contains(TEXT("_Light")) || Name.Contains(TEXT("_Heavy"));
	}

	template <typename T>
	T* ReadPaceBrainProperty(const USLEnemyBrainComponent* Brain, const TCHAR* Name)
	{
		const FObjectPropertyBase* Prop = Brain ? FindFProperty<FObjectPropertyBase>(Brain->GetClass(), Name) : nullptr;
		return Prop ? Cast<T>(Prop->GetObjectPropertyValue_InContainer(Brain)) : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossPaceFastAndSkillHeavy, "SoulsLike.Boss.MoveSet.FastAndSkillHeavy",
	SLBossPaceContentHelpers::PaceTestFlags)
bool FSLBossPaceFastAndSkillHeavy::RunTest(const FString& Parameters)
{
	using namespace SLBossPaceContentHelpers;

	FSLTestWorld World;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const ASLEnemyCharacter* Boss = BossClass ? World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
	const USLEnemyBrainComponent* Brain = Boss ? Boss->FindComponentByClass<USLEnemyBrainComponent>() : nullptr;
	const USLMoveSet* MoveSet = ReadPaceBrainProperty<USLMoveSet>(Brain, TEXT("MoveSet"));
	if (!TestNotNull(TEXT("seri seti"), MoveSet)) return false;

	// Seriler arası nefes çok kısa
	for (const TCHAR* Prop : { TEXT("Personality"), TEXT("Personality2") })
	{
		const USLEnemyPersonality* Personality = ReadPaceBrainProperty<USLEnemyPersonality>(Brain, Prop);
		if (TestNotNull(Prop, Personality))
		{
			TestTrue(FString::Printf(TEXT("%s bekleme <= 0,3 sn (%.2f)"), Prop, Personality->AttackInterval.Y),
				Personality->AttackInterval.Y <= 0.3f + KINDA_SMALL_NUMBER);
		}
	}

	// Hızlanınca da adil: her açılış hazırlığı beynin adalet sınırının üstünde (oyunda uyarı çıkmaz)
	const FFloatProperty* FairProp = Brain ? FindFProperty<FFloatProperty>(Brain->GetClass(), TEXT("MinFairWindup")) : nullptr;
	const float MinFair = FairProp ? FairProp->GetPropertyValue_InContainer(Brain) : 0.4f;
	TestTrue(FString::Printf(TEXT("boss adalet sınırı 0,3 sn altına inmez (%.2f)"), MinFair), MinFair >= 0.3f - KINDA_SMALL_NUMBER);

	int32 SkillStrings = 0;
	int32 RetreatStrings = 0;
	for (const FSLAttackString& String : MoveSet->Strings)
	{
		const FString Name = String.Name.ToString();
		TestTrue(FString::Printf(TEXT("%s açılış <= 0,15"), *Name), String.OpeningTime <= 0.15f + KINDA_SMALL_NUMBER);
		TestTrue(FString::Printf(TEXT("%s ıska payı <= 0,3"), *Name), String.WhiffOpeningBonus <= 0.3f + KINDA_SMALL_NUMBER);
		RetreatStrings += String.RetreatChance >= 0.3f;

		bool bHasSkill = false;
		bool bPrevHeavy = false;
		for (const FSLStringLink& Link : String.Links)
		{
			const USLMeleeAttackAbility* Ability = Link.Ability ? Link.Ability->GetDefaultObject<USLMeleeAttackAbility>() : nullptr;
			if (!TestNotNull(*FString::Printf(TEXT("%s halka yeteneği"), *Name), Ability)) continue;
			const FString AbilityName = Ability->GetClass()->GetName();
			const bool bHeavy = Ability->AttackType == ESLAttackType::Heavy;

			TestFalse(FString::Printf(TEXT("%s: art arda ağır (%s)"), *Name, *AbilityName), bHeavy && (bPrevHeavy || Link.ComboSteps > 1));
			bPrevHeavy = bHeavy;
			bHasSkill |= !IsPlainAttack(Ability);

			// Düz vuruş hızlı, skiller de hızlandırılmış
			const float MinRate = IsPlainAttack(Ability) ? 1.3f : 1.2f;
			TestTrue(FString::Printf(TEXT("%s hızı >= %.1f (%.2f)"), *AbilityName, MinRate, Ability->PlayRate),
				Ability->PlayRate >= MinRate - KINDA_SMALL_NUMBER);
			const float Windup = Ability->GetOpeningWindup();
			TestTrue(FString::Printf(TEXT("%s hazırlık %.2f >= adalet sınırı %.2f"), *AbilityName, Windup, MinFair),
				Windup < 0.f || Windup >= MinFair - 0.02f);
		}
		SkillStrings += bHasSkill;
	}
	TestTrue(FString::Printf(TEXT("serilerin çoğu skill içerir (%d/%d)"), SkillStrings, MoveSet->Strings.Num()),
		SkillStrings * 10 >= MoveSet->Strings.Num() * 7);
	TestTrue(FString::Printf(TEXT("Jump B sık: en az 5 seri geri sekebilir (%d)"), RetreatStrings), RetreatStrings >= 5);

	// Gerçek zıplama: tepe ~80 cm. Kısa uçuşta da yükselsin diye sıçrayışta yerçekimi artar.
	const UClass* HopClass = LoadClass<USLRetreatHopAbility>(nullptr, TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_RetreatHop.GA_Boss_RetreatHop_C"));
	const USLRetreatHopAbility* Hop = HopClass ? HopClass->GetDefaultObject<USLRetreatHopAbility>() : nullptr;
	if (TestNotNull(TEXT("geri sekme"), Hop))
	{
		const float Apex = USLRetreatHopAbility::HopApexHeight(Hop->GetHopAirTime(), 980.f * Hop->GetHopGravityScale());
		TestTrue(FString::Printf(TEXT("tepe >= 75 cm (%.0f)"), Apex), Apex >= 75.f);
	}
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossPaceCloseInAfterHop, "SoulsLike.Boss.MoveSet.CloseInAfterJumpB",
	SLBossPaceContentHelpers::PaceTestFlags)
bool FSLBossPaceCloseInAfterHop::RunTest(const FString& Parameters)
{
	using namespace SLBossPaceContentHelpers;

	FSLTestWorld World;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const ASLEnemyCharacter* Boss = BossClass ? World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
	USLEnemyBrainComponent* Brain = Boss ? Boss->FindComponentByClass<USLEnemyBrainComponent>() : nullptr;
	if (!TestNotNull(TEXT("beyin"), Brain)) return false;

	// Jump B ~7,5 m geri götürür: oradan hep bir skille atılarak gelir
	for (int32 Try = 0; Try < 20; ++Try)
	{
		Brain->NotifyRetreated();
		const FSLAttackString* String = Brain->GetString(Brain->ChooseString(950.f));
		const FString Name = String ? String->Name.ToString() : TEXT("-");
		if (!TestTrue(FString::Printf(TEXT("sekmeden sonra atılma skili (%s)"), *Name), String && String->bGapCloser)) break;
	}
	return true;
}

#endif
