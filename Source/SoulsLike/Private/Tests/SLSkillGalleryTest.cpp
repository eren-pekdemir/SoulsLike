// Skill galerisi: her bölmede bir boss tek hamlesini durmadan yapar; oyuncu yoksa kuklaya, gelince oyuncuya.

#include "Abilities/SLMeleeAttackAbility.h"
#include "AI/SLBossRules.h"
#include "AI/SLEnemyBrainComponent.h"
#include "AI/SLMoveSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPracticeDummy.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLSkillGalleryTestHelpers
{
	constexpr EAutomationTestFlags GalleryTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGalleryPicksTarget, "SoulsLike.Gallery.PlayerFirstThenDummy",
	SLSkillGalleryTestHelpers::GalleryTestFlags)
bool FSLGalleryPicksTarget::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	AActor* Player = World.Get()->SpawnActor<AActor>();
	AActor* Dummy = World.Get()->SpawnActor<AActor>();
	TestTrue(TEXT("oyuncu görülüyorsa oyuncu"), SLBossRules::PickCombatTarget(Player, Dummy) == Player);
	TestTrue(TEXT("oyuncu yoksa kukla"), SLBossRules::PickCombatTarget(nullptr, Dummy) == Dummy);
	TestTrue(TEXT("ikisi de yoksa hedef yok"), SLBossRules::PickCombatTarget(nullptr, nullptr) == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGalleryDummySurvives, "SoulsLike.Gallery.DummyNeverDies",
	SLSkillGalleryTestHelpers::GalleryTestFlags)
bool FSLGalleryDummySurvives::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASLPracticeDummy* Dummy = World.Get()->SpawnActor<ASLPracticeDummy>(ASLPracticeDummy::StaticClass(), FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("kukla"), Dummy)) return false;
	UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Dummy)->InitAbilityActorInfo(Dummy, Dummy);
	Dummy->ApplyDirectDamage(Dummy->GetMaxHealth() * 10.f, nullptr);
	TestFalse(TEXT("ölmez"), Dummy->IsDead());
	TestEqual(TEXT("canı hemen dolar"), Dummy->GetHealth(), Dummy->GetMaxHealth(), 0.01f);
	TestTrue(TEXT("canı var"), Dummy->GetMaxHealth() > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGalleryDummyHasHead, "SoulsLike.Gallery.DummyHasHeadOnBody",
	SLSkillGalleryTestHelpers::GalleryTestFlags)
bool FSLGalleryDummyHasHead::RunTest(const FString& Parameters)
{
	// Parçalı gövde (SK_Guard) kafasız görünmesin: kafa gövdeye takılı ve onun pozunu izler
	const ASLPracticeDummy* CDO = GetDefault<ASLPracticeDummy>();
	const USkeletalMeshComponent* Head = CDO ? CDO->GetHead() : nullptr;
	if (!TestNotNull(TEXT("kafa bileşeni"), Head)) return false;
	TestTrue(TEXT("gövdeye takılı"), Head->GetAttachParent() == CDO->GetMesh());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGalleryClothOnlyForPlayerFight, "SoulsLike.Gallery.ClothOnlyWhenFightingPlayer",
	SLSkillGalleryTestHelpers::GalleryTestFlags)
bool FSLGalleryClothOnlyForPlayerFight::RunTest(const FString& Parameters)
{
	// 21 pelerin simülasyonu kareyi 120 ms'ye çıkarıyordu: kukla ve kuklaya vuran boss simüle etmez
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASLPracticeDummy* Dummy = World.Get()->SpawnActor<ASLPracticeDummy>(ASLPracticeDummy::StaticClass(), FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	AActor* Other = World.Get()->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("kukla"), Dummy)) return false;
	TestTrue(TEXT("kuklanın kumaşı simüle edilmez"), Dummy->GetMesh()->bDisableClothSimulation);

	TestFalse(TEXT("kuklaya vururken kumaş yok"), ASLCharacterBase::SimulatesClothAgainst(Dummy));
	TestTrue(TEXT("oyuncuya (başka hedefe) karşı kumaş var"), ASLCharacterBase::SimulatesClothAgainst(Other));
	TestTrue(TEXT("hedefsizken kumaş var"), ASLCharacterBase::SimulatesClothAgainst(nullptr));

	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	ASLEnemyCharacter* Boss = BossClass ? World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(300, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	Boss->SetClothSimulated(false);
	TestTrue(TEXT("kapatınca kapalı"), Boss->GetMesh()->bDisableClothSimulation);
	Boss->SetClothSimulated(true);
	TestFalse(TEXT("açınca açık"), Boss->GetMesh()->bDisableClothSimulation);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGalleryLoopSkipsToken, "SoulsLike.Gallery.TestLoopIgnoresAttackToken",
	SLSkillGalleryTestHelpers::GalleryTestFlags)
bool FSLGalleryLoopSkipsToken::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASLEnemyCharacter* Boss = BossClass ? World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
	USLEnemyBrainComponent* Brain = Boss ? Boss->FindComponentByClass<USLEnemyBrainComponent>() : nullptr;
	if (!TestNotNull(TEXT("beyin"), Brain)) return false;

	// Yan yana bölmeler tek jetonu paylaşırsa sırayla beklerler: deneme döngüsü jetona bakmaz
	TestTrue(TEXT("normalde jeton kullanır"), Brain->UsesAttackTokens());
	Brain->SetTestString(TEXT("1"));
	TestFalse(TEXT("deneme döngüsünde jeton yok"), Brain->UsesAttackTokens());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGalleryMoveSet, "SoulsLike.Gallery.MoveSetHasOneStringPerSkill",
	SLSkillGalleryTestHelpers::GalleryTestFlags)
bool FSLGalleryMoveSet::RunTest(const FString& Parameters)
{
	const USLMoveSet* MoveSet = LoadObject<USLMoveSet>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/DA_MoveSet_Gallery.DA_MoveSet_Gallery"));
	if (!TestNotNull(TEXT("DA_MoveSet_Gallery"), MoveSet)) return false;
	TestTrue(FString::Printf(TEXT("en az 10 bölme (%d)"), MoveSet->Strings.Num()), MoveSet->Strings.Num() >= 10);
	for (const FSLAttackString& String : MoveSet->Strings)
	{
		TestTrue(FString::Printf(TEXT("%s adı var"), *String.Name.ToString()), !String.Name.IsNone());
		TestTrue(FString::Printf(TEXT("%s yetenekleri dolu"), *String.Name.ToString()),
			!String.Links.IsEmpty() && !String.Links.ContainsByPredicate([](const FSLStringLink& L) { return !L.Ability; }));
	}
	return true;
}

#endif
