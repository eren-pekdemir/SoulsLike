// Boss daha zor ölür: canı 3 katı, Sha Chi'si daha geç biter, sendelemiyorken vuruşların çoğunu bloklar.

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLAttributeSet.h"
#include "AI/SLEnemyPersonality.h"
#include "Characters/SLEnemyCharacter.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossToughness, "SoulsLike.Boss.Content.ToughToKill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossToughness::RunTest(const FString& Parameters)
{
	constexpr float MinHealth = 1800.f;      // eskisi 600: 3 katı
	constexpr float MinShaChi = 250.f;       // eskisi 100
	constexpr float MinBlockChance = 0.8f;   // eskisi 0.4

	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	if (!Boss->HasActorBegunPlay()) Boss->DispatchBeginPlay();
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	if (!TestNotNull(TEXT("ASC"), ASC)) return false;

	TestTrue(FString::Printf(TEXT("can %.0f"), Boss->GetMaxHealth()), Boss->GetMaxHealth() >= MinHealth);
	TestEqual(TEXT("dolu başlar"), Boss->GetHealth(), Boss->GetMaxHealth());
	const float MaxGuard = ASC->GetNumericAttribute(USLAttributeSet::GetMaxGuardAttribute());
	TestTrue(FString::Printf(TEXT("Sha Chi %.0f"), MaxGuard), MaxGuard >= MinShaChi);
	TestEqual(TEXT("Sha Chi dolu başlar"), ASC->GetNumericAttribute(USLAttributeSet::GetGuardAttribute()), MaxGuard);

	for (const TCHAR* Path : { TEXT("/Game/SoulsLike/Enemies/Personality/DA_Personality_Swordsman_P1.DA_Personality_Swordsman_P1"),
		TEXT("/Game/SoulsLike/Enemies/Personality/DA_Personality_Swordsman_P2.DA_Personality_Swordsman_P2") })
	{
		const USLEnemyPersonality* P = LoadObject<USLEnemyPersonality>(nullptr, Path);
		if (!TestNotNull(Path, P)) continue;
		TestTrue(FString::Printf(TEXT("%s blok şansı %.2f"), *P->GetName(), P->BlockChance), P->BlockChance >= MinBlockChance);
	}
	return true;
}

#endif
