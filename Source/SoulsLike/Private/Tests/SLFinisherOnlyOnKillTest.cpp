// Fatal attack yalnızca en sonda: düşmanı öldüren vuruşta her zaman, ondan önce asla (Sha Chi kırılması, yerde yatma).

#include "Abilities/SLFinisherAbility.h"
#include "Characters/SLEnemyCharacter.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFinisherOnlyOnKill, "SoulsLike.Combat.Finisher.OnlyOnKillingBlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFinisherOnlyOnKill::RunTest(const FString& Parameters)
{
	const UClass* FinisherClass = LoadClass<USLFinisherAbility>(nullptr, TEXT("/Game/SoulsLike/GAS/Ability/GA_Finisher.GA_Finisher_C"));
	if (!TestNotNull(TEXT("oyuncu bitiricisi"), FinisherClass)) return false;
	const USLFinisherAbility* Finisher = FinisherClass->GetDefaultObject<USLFinisherAbility>();
	TestTrue(TEXT("yalnızca öldüren vuruşta"), Finisher->IsOnlyOnKillingBlow());

	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Attacker = World.Get()->SpawnActor<AActor>();
	AActor* Victim = World.Get()->SpawnActor<AActor>();
	// Yakında başka düşman da var (eski kuralda "son düşman" değilse zar atılırdı)
	UClass* EnemyClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	World.Get()->SpawnActor<ASLEnemyCharacter>(EnemyClass, FVector(300.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("saldıran"), Attacker) || !TestNotNull(TEXT("kurban"), Victim)) return false;

	// Öldüren vuruş: hafif de olsa, bekleme süresi dolmamış da olsa hep fatal attack
	bool bAll = true;
	for (int32 i = 0; i < 30; ++i) bAll &= Finisher->RollLethalFinisher(Attacker, Victim, /*bHeavyHit*/ false);
	TestTrue(TEXT("öldüren vuruş hep fatal attack"), bAll);
	// Ölmeden önce yok
	TestNull(TEXT("yerde yatana fatal attack yok"), Finisher->FindGroundTarget(Attacker));
	TestNull(TEXT("Sha Chi kırılmasında fatal attack yok"), Finisher->FindExecutionTarget(Attacker));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFinisherSideDamageNotLethal, "SoulsLike.Combat.Finisher.SideDamageLeavesLastBlowToSword",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFinisherSideDamageNotLethal::RunTest(const FString& Parameters)
{
	// Kaçış kesiği ve kılıç dalgası öldürmez: son vuruş kılıçla gelsin, fatal attack oynasın
	TestEqual(TEXT("öldürmeyecekse aynen"), USLFinisherAbility::NonLethalDamage(30.f, 100.f), 30.f);
	TestEqual(TEXT("öldürecekse 1 can bırakır"), USLFinisherAbility::NonLethalDamage(50.f, 20.f), 19.f);
	TestEqual(TEXT("1 canda hasar yok"), USLFinisherAbility::NonLethalDamage(50.f, 1.f), 0.f);
	return true;
}

#endif
