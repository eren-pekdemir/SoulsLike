// Boss faz 2'yi görmeden ölemez: geçiş beklerken (infaz) can 1'in altına inmez.
// Faz 2 canın %70'inde, sersemlik ya da vurulma beklemeden o an başlar.

#include "AI/SLBossPhaseComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Misc/AutomationTest.h"
#include "SLGameplayTags.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossPhaseFloor, "SoulsLike.Boss.Phase.CannotDieBeforePhase2",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossPhaseFloor::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	if (!Boss->HasActorBegunPlay()) Boss->DispatchBeginPlay();
	USLBossPhaseComponent* Phase = Boss->FindComponentByClass<USLBossPhaseComponent>();
	if (!TestNotNull(TEXT("faz bileşeni"), Phase)) return false;

	// İnfaz sürüyor (geçişin beklediği tek durum): eşik geçilse de dev vuruş bile öldürmez
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	ASC->AddLooseGameplayTag(SLGameplayTags::State_BeingExecuted);
	Boss->ApplyDirectDamage(Boss->GetMaxHealth() * 3.f, nullptr);
	TestFalse(TEXT("faz 1'de ölmez"), Boss->IsDead());
	TestEqual(TEXT("1 can kalır"), Boss->GetHealth(), 1.f, 0.01f);
	TestTrue(TEXT("faz 1'de öldüren vuruş yok (fatal attack açılmaz)"), Boss->GetHealthFloor() > 0.f);

	// İnfaz bitti: geçiş bekleme sayacıyla kendiliğinden başlar
	ASC->RemoveLooseGameplayTag(SLGameplayTags::State_BeingExecuted);
	World.Advance(0.5f, 1.f / 30.f);
	TestTrue(TEXT("infaz bitince faz 2 başlar"), Phase->HasShifted());
	TestEqual(TEXT("faz 2'de taban yok"), Boss->GetHealthFloor(), 0.f);
	Boss->ApplyDirectDamage(Boss->GetMaxHealth(), nullptr);
	TestTrue(TEXT("faz 2'de ölür"), Boss->IsDead());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossPhaseAt70, "SoulsLike.Boss.Phase.ShiftsAt70EvenWhileStaggered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossPhaseAt70::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	if (!Boss->HasActorBegunPlay()) Boss->DispatchBeginPlay();
	USLBossPhaseComponent* Phase = Boss->FindComponentByClass<USLBossPhaseComponent>();
	if (!TestNotNull(TEXT("faz bileşeni"), Phase)) return false;
	TestEqual(TEXT("eşik %70"), Phase->GetPhaseThreshold(), 0.7f, 0.001f);

	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	Boss->ApplyDirectDamage(Boss->GetMaxHealth() * 0.25f, nullptr);
	TestFalse(TEXT("%75'te faz 1"), Phase->HasShifted());

	// Sersem ve vurulurken bile eşik geçildiği an geçiş başlar; sersemlik biter
	ASC->SetLooseGameplayTagCount(SLGameplayTags::State_Staggered, 1);
	Boss->ApplyDirectDamage(Boss->GetMaxHealth() * 0.1f, nullptr);
	TestTrue(TEXT("%65'te hemen faz 2"), Phase->HasShifted());
	TestFalse(TEXT("sersemlik kalktı"), ASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));
	TestFalse(TEXT("tükenme bitti"), Boss->IsExhausted());
	TestFalse(TEXT("sendeleme beklenen durum değil"), USLBossPhaseComponent::GetShiftWaitTags().HasTagExact(SLGameplayTags::State_Staggered));
	return true;
}

#endif
