// Blok yayı: kılıç darbesi önden (±45°) tutulur; uçan kılıç gibi mermiler geniş bir yaydan (yan dahil) tutulur.

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLHitDirection.h"
#include "Engine/StaticMeshActor.h"
#include "SLGameplayTags.h"
#include "SLTestWorld.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockArc, "SoulsLike.Combat.Block.ProjectilesBlockedFromTheSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBlockArc::RunTest(const FString& Parameters)
{
	using SLCombat::IsInBlockArc;
	// Savunan +X'e bakıyor; saldıranın geldiği açı (derece)
	TestTrue(TEXT("kılıç önden"), IsInBlockArc(30.f, /*bProjectile*/ false));
	TestFalse(TEXT("kılıç yandan tutulmaz"), IsInBlockArc(80.f, false));
	TestTrue(TEXT("uçan kılıç yandan tutulur"), IsInBlockArc(80.f, true));
	TestTrue(TEXT("uçan kılıç çaprazdan tutulur"), IsInBlockArc(-100.f, true));
	TestFalse(TEXT("arkadan hiçbir şey tutulmaz"), IsInBlockArc(170.f, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockDivingSword, "SoulsLike.Combat.Block.DivingSwordJudgedByTravelDirection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBlockDivingSword::RunTest(const FString& Parameters)
{
	// Yukarıdan dalan kılıç değdiğinde neredeyse tam tepededir: yönü konumundan değil uçuşundan okunur
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* PlayerClass = LoadClass<ASLCharacterBase>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	ASLCharacterBase* Player = PlayerClass ? World.Get()->SpawnActor<ASLCharacterBase>(PlayerClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
	if (!TestNotNull(TEXT("oyuncu"), Player)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player);
	ASC->InitAbilityActorInfo(Player, Player);
	ASC->SetLooseGameplayTagCount(SLGameplayTags::State_Blocking, 1);

	// Önden gelip dalan kılıç (-X'e uçuyor), değdiği an ucu oyuncunun biraz gerisinde
	AActor* FrontSword = World.Get()->SpawnActor<AStaticMeshActor>(FVector(-10, 0, 220), FRotator(-70, 180, 0), Params);
	TestTrue(TEXT("önden dalan kılıç tutulur"), Player->IsBlockingAgainst(FrontSword));

	// Tam tepeden düşen kılıç da tutulur
	AActor* TopSword = World.Get()->SpawnActor<AStaticMeshActor>(FVector(0, 0, 250), FRotator(-90, 0, 0), Params);
	TestTrue(TEXT("tepeden düşen tutulur"), Player->IsBlockingAgainst(TopSword));

	// Arkadan gelen (+X'e uçuyor), ucu oyuncunun önüne geçmiş: tutulmaz
	AActor* BackSword = World.Get()->SpawnActor<AStaticMeshActor>(FVector(10, 0, 220), FRotator(-20, 0, 0), Params);
	TestFalse(TEXT("arkadan gelen tutulmaz"), Player->IsBlockingAgainst(BackSword));
	return true;
}

#endif
