// Blok/parry erişimi: basılı tutulan blok saldırı bitince başlar, blok başlarken oyuncu tehdide döner,
// renksiz ağır vuruş da savuşturulur, Iai bloklanır.

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "Misc/AutomationTest.h"
#include "SLGameplayTags.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLBlockReachTestHelpers
{
	constexpr EAutomationTestFlags BlockReachTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	struct FBlockReachDuel
	{
		ASLPlayerCharacter* Player = nullptr;
		ASLEnemyCharacter* Boss = nullptr;
		UAbilitySystemComponent* PlayerASC = nullptr;
	};

	// Oyuncu orijinde PlayerYaw'a bakar, boss +X'te 300 cm ötede ona bakar
	bool SpawnBlockReachDuel(UWorld* World, FBlockReachDuel& Out, float PlayerYaw)
	{
		UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
		UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
			TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Out.Player = PlayerClass ? World->SpawnActor<ASLPlayerCharacter>(PlayerClass, FVector(0, 0, 100), FRotator(0, PlayerYaw, 0), Params) : nullptr;
		Out.Boss = BossClass ? World->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(300, 0, 100), FRotator(0, 180, 0), Params) : nullptr;
		if (!Out.Player || !Out.Boss) return false;
		Out.PlayerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Out.Player);
		Out.PlayerASC->InitAbilityActorInfo(Out.Player, Out.Player);
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Out.Boss)->InitAbilityActorInfo(Out.Boss, Out.Boss);
		// Test dünyasında BeginPlay yok: blok yeteneği elle verilir
		UClass* BlockClass = LoadClass<UGameplayAbility>(nullptr, TEXT("/Game/SoulsLike/GAS/Ability/GA_Block.GA_Block_C"));
		if (!BlockClass) return false;
		Out.PlayerASC->GiveAbility(FGameplayAbilitySpec(BlockClass, 1));
		return true;
	}

	bool IsBlocking(const FBlockReachDuel& Duel)
	{
		return Duel.PlayerASC->HasMatchingGameplayTag(SLGameplayTags::State_Blocking);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockReachHeldAfterAttack, "SoulsLike.Combat.BlockReach.HeldBlockStartsAfterAttack",
	SLBlockReachTestHelpers::BlockReachTestFlags)
bool FSLBlockReachHeldAfterAttack::RunTest(const FString& Parameters)
{
	using namespace SLBlockReachTestHelpers;
	FSLTestWorld World;
	FBlockReachDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnBlockReachDuel(World.Get(), Duel, 0.f))) return false;

	// Kılıç sallanırken basılan blok o an başlamaz...
	Duel.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_Attacking, 1);
	Duel.Player->PressBlock();
	TestFalse(TEXT("saldırı sürerken blok yok"), IsBlocking(Duel));

	// ...ama tuş basılı kaldıkça saldırı biter bitmez başlar
	Duel.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_Attacking, 0);
	// Test dünyasında aktör tick'i kayıtlı değil (BeginPlay yok): bir kareyi elle işlet
	Duel.Player->Tick(1.f / 30.f);
	TestTrue(TEXT("saldırı bitince blok başlar"), IsBlocking(Duel));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockReachResumesAfterHit, "SoulsLike.Combat.BlockReach.HeldBlockResumesAfterHitReact",
	SLBlockReachTestHelpers::BlockReachTestFlags)
bool FSLBlockReachResumesAfterHit::RunTest(const FString& Parameters)
{
	using namespace SLBlockReachTestHelpers;
	FSLTestWorld World;
	FBlockReachDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnBlockReachDuel(World.Get(), Duel, 0.f))) return false;

	// Hasar tepkisi sürerken basılan blok hemen başlar (sonraki darbe tutulsun)
	Duel.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_HitReact, 1);
	Duel.Player->PressBlock();
	TestTrue(TEXT("hasar tepkisinde blok başlar"), IsBlocking(Duel));

	// Darbe tepkisinin montajı blok montajını kesti (blok bitti) ama tuş hâlâ basılı:
	// sonraki karede blok kendiliğinden geri gelir
	Duel.PlayerASC->CancelAbilities();
	TestFalse(TEXT("blok kesildi"), IsBlocking(Duel));
	Duel.Player->Tick(1.f / 30.f);
	TestTrue(TEXT("tuş basılıyken blok geri gelir"), IsBlocking(Duel));
	TestTrue(TEXT("sonraki darbe bloklanır"),
		Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Light, false, ESLAttackColor::None) == ESLHitResult::Blocked);

	// Bırakınca geri gelmez
	Duel.Player->ReleaseBlock();
	Duel.PlayerASC->CancelAbilities();
	Duel.Player->Tick(1.f / 30.f);
	TestFalse(TEXT("bırakılınca blok yok"), IsBlocking(Duel));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockReachFacesThreat, "SoulsLike.Combat.BlockReach.BlockFacesNearestEnemy",
	SLBlockReachTestHelpers::BlockReachTestFlags)
bool FSLBlockReachFacesThreat::RunTest(const FString& Parameters)
{
	using namespace SLBlockReachTestHelpers;
	FSLTestWorld World;
	FBlockReachDuel Duel;
	// Oyuncu boss'a yan dönük (90°): blok başlayınca boss'a döner, vuruş önden gelir
	if (!TestTrue(TEXT("düello"), SpawnBlockReachDuel(World.Get(), Duel, 90.f))) return false;
	Duel.Player->PressBlock();
	TestTrue(TEXT("blok başladı"), IsBlocking(Duel));
	TestTrue(FString::Printf(TEXT("boss'a döndü (yaw %.1f)"), Duel.Player->GetActorRotation().Yaw),
		FMath::Abs(FMath::FindDeltaAngleDegrees(Duel.Player->GetActorRotation().Yaw, 0.f)) < 5.f);
	TestTrue(TEXT("yandan gelen vuruş bloklanır"),
		Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Light, false, ESLAttackColor::None) == ESLHitResult::Blocked);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockReachIaiBlockable, "SoulsLike.Combat.BlockReach.IaiBlockable",
	SLBlockReachTestHelpers::BlockReachTestFlags)
bool FSLBlockReachIaiBlockable::RunTest(const FString& Parameters)
{
	// Renk tasarımı: Iai renksiz, yalnızca kırmızı bloğu deler. Uyarısız bloklanamaz vuruş olmasın.
	UClass* IaiClass = LoadClass<USLMeleeAttackAbility>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Iai.GA_Boss_Iai_C"));
	if (!TestNotNull(TEXT("GA_Boss_Iai"), IaiClass)) return false;
	const USLMeleeAttackAbility* Iai = IaiClass->GetDefaultObject<USLMeleeAttackAbility>();
	TestTrue(TEXT("Iai renksiz"), Iai->GetEffectiveColor() == ESLAttackColor::None);
	TestFalse(TEXT("Iai bloklanır/savuşturulur"), Iai->IsUnblockable());
	return true;
}

#endif
