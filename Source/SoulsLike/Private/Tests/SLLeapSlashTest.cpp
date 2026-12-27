// Atılma kesiği (Person_1): Swordsman uzaktaki oyuncuya takla atarak gelir. Oyuncuda yok (yalnızca düşmanın).

#include "Abilities/SLMeleeAttackAbility.h"
#include "AI/SLMoveSet.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "AI/SLEnemyBrainComponent.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLLeapSlashTestHelpers
{
	constexpr EAutomationTestFlags LeapTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	constexpr float LeapMinRange = 350.f;
	constexpr float LeapMaxRange = 750.f;

	const USLMeleeAttackAbility* LoadLeapAbility(const TCHAR* Path)
	{
		const UClass* Class = LoadClass<USLMeleeAttackAbility>(nullptr, Path);
		return Class ? Class->GetDefaultObject<USLMeleeAttackAbility>() : nullptr;
	}

	int32 CountWeaponTraces(const UAnimMontage* Montage)
	{
		int32 Count = 0;
		for (const FAnimNotifyEvent& Event : Montage->Notifies)
		{
			Count += Event.NotifyStateClass && Event.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>();
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLLeapSlashDistanceRule, "SoulsLike.Combat.LeapSlash.DistanceRule",
	SLLeapSlashTestHelpers::LeapTestFlags)
bool FSLLeapSlashDistanceRule::RunTest(const FString& Parameters)
{
	using namespace SLLeapSlashTestHelpers;
	constexpr float Cooldown = 8.f;
	constexpr float Rested = 100.f;
	TestTrue(TEXT("orta mesafe: atılır"), ASLPlayerCharacter::ShouldLeapSlash(500.f, LeapMinRange, LeapMaxRange, false, Rested, Cooldown));
	TestFalse(TEXT("yakın: normal saldırı"), ASLPlayerCharacter::ShouldLeapSlash(200.f, LeapMinRange, LeapMaxRange, false, Rested, Cooldown));
	TestFalse(TEXT("çok uzak: atılmaz"), ASLPlayerCharacter::ShouldLeapSlash(900.f, LeapMinRange, LeapMaxRange, false, Rested, Cooldown));
	TestFalse(TEXT("saldırı sürerken: komboyu bozmaz"), ASLPlayerCharacter::ShouldLeapSlash(500.f, LeapMinRange, LeapMaxRange, true, Rested, Cooldown));
	TestFalse(TEXT("hedef yok"), ASLPlayerCharacter::ShouldLeapSlash(-1.f, LeapMinRange, LeapMaxRange, false, Rested, Cooldown));
	// Arada bir: az önce atıldıysa uzakta da normal saldırı
	TestFalse(TEXT("bekleme dolmadı"), ASLPlayerCharacter::ShouldLeapSlash(500.f, LeapMinRange, LeapMaxRange, false, 3.f, Cooldown));
	TestTrue(TEXT("bekleme doldu"), ASLPlayerCharacter::ShouldLeapSlash(500.f, LeapMinRange, LeapMaxRange, false, Cooldown + 0.1f, Cooldown));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLLeapSlashContent, "SoulsLike.Combat.LeapSlash.Content",
	SLLeapSlashTestHelpers::LeapTestFlags)
bool FSLLeapSlashContent::RunTest(const FString& Parameters)
{
	using namespace SLLeapSlashTestHelpers;

	const TCHAR* PlayerPath = TEXT("/Game/SoulsLike/GAS/Ability/GA_Player_LeapSlash.GA_Player_LeapSlash_C");
	const TCHAR* BossPath = TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_LeapSlash.GA_Boss_LeapSlash_C");
	for (const TCHAR* Path : { PlayerPath, BossPath })
	{
		const USLMeleeAttackAbility* Leap = LoadLeapAbility(Path);
		if (!TestNotNull(Path, Leap)) return false;
		TestTrue(TEXT("ağır vuruş"), Leap->AttackType == ESLAttackType::Heavy);
		TestTrue(FString::Printf(TEXT("biraz hızlı (%.2f)"), Leap->PlayRate), Leap->PlayRate >= 1.3f && Leap->PlayRate <= 1.6f);
		TestTrue(TEXT("mıknatıs atılma menzilini kapsar"), Leap->GetMagnetRange() >= LeapMaxRange);
		TestFalse(TEXT("ilk kesikte iptal açılmaz: takla yarıda kesilmez"), Leap->OpensCancelWindowEarly());
		if (!TestEqual(TEXT("tek adım"), Leap->GetSteps().Num(), 1)) return false;

		const UAnimMontage* Montage = Leap->GetSteps()[0].Montage;
		if (!TestNotNull(TEXT("montaj"), Montage)) return false;
		TestEqual(TEXT("iki kesik: havada ve takladan sonra"), CountWeaponTraces(Montage), 2);
		const float Duration = Montage->GetPlayLength() / Leap->PlayRate;
		TestTrue(FString::Printf(TEXT("sonunda vakit kaybetmez (%.2f sn)"), Duration), Duration <= 1.7f);

		// Animasyon ileri gider (kaynak klip ters yöne bakıyordu)
		const UAnimSequence* Seq = Cast<UAnimSequence>(Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference());
		if (!TestNotNull(TEXT("klip"), Seq)) return false;
		TestTrue(TEXT("root motion açık"), Seq->bEnableRootMotion);
		const FVector Travel = Seq->ExtractRootMotionFromRange(0.0, Seq->GetPlayLength(), FAnimExtractContext()).GetTranslation();
		TestTrue(FString::Printf(TEXT("ileri gider (%s)"), *Travel.ToCompactString()), Travel.Y > 150.f && FMath::Abs(Travel.X) < Travel.Y);
	}

	// Oyuncu: Person_1 takla kesiği yalnızca düşmanın; oyuncunun saldırı tuşu uzakta da normal saldırı
	const UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	const ASLPlayerCharacter* Player = PlayerClass ? PlayerClass->GetDefaultObject<ASLPlayerCharacter>() : nullptr;
	if (!TestNotNull(TEXT("oyuncu"), Player)) return false;
	const UClass* PlayerLeap = LoadClass<USLMeleeAttackAbility>(nullptr, PlayerPath);
	TestNull(TEXT("oyuncuda atılma kesiği yok"), Player->GetLeapSlashAbility().Get());
	TestFalse(TEXT("oyuncuya verilmemiş"), Player->GetStartupAbilities().Contains(PlayerLeap));

	// Swordsman: uzaktayken seçebileceği bir seri
	FSLTestWorld World;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const ASLEnemyCharacter* Boss = BossClass ? World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, SpawnParams) : nullptr;
	if (!TestNotNull(TEXT("swordsman"), Boss)) return false;
	const UClass* BossLeap = LoadClass<USLMeleeAttackAbility>(nullptr, BossPath);
	TestTrue(TEXT("swordsman'a verilmiş"), Boss->GetStartupAbilities().Contains(BossLeap));

	const USLEnemyBrainComponent* Brain = Boss->FindComponentByClass<USLEnemyBrainComponent>();
	const FObjectPropertyBase* Prop = Brain ? FindFProperty<FObjectPropertyBase>(Brain->GetClass(), TEXT("MoveSet")) : nullptr;
	const USLMoveSet* MoveSet = Prop ? Cast<USLMoveSet>(Prop->GetObjectPropertyValue_InContainer(Brain)) : nullptr;
	if (!TestNotNull(TEXT("seri seti"), MoveSet)) return false;
	const FSLAttackString* LeapString = MoveSet->Strings.FindByPredicate([BossLeap](const FSLAttackString& S)
	{
		return S.Links.Num() > 0 && S.Links[0].Ability == BossLeap;
	});
	if (!TestNotNull(TEXT("atılma serisi"), LeapString)) return false;
	TestTrue(TEXT("uzaktan atılır"), LeapString->bGapCloser);
	TestTrue(TEXT("menzil uzak"), LeapString->MinRange >= 300.f && LeapString->MaxRange <= 800.f && LeapString->MaxRange > LeapString->MinRange);
	TestTrue(TEXT("yalnızca 2. fazda"), LeapString->PhaseMask == 0b10);

	// Skill galerisinde kendi bölmesi var
	const USLMoveSet* Gallery = LoadObject<USLMoveSet>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/DA_MoveSet_Gallery.DA_MoveSet_Gallery"));
	if (!TestNotNull(TEXT("galeri seri seti"), Gallery)) return false;
	TestTrue(TEXT("galeride atılma kesiği"), Gallery->Strings.ContainsByPredicate([BossLeap](const FSLAttackString& S)
	{
		return S.Links.Num() == 1 && S.Links[0].Ability == BossLeap;
	}));
	return true;
}

#endif
