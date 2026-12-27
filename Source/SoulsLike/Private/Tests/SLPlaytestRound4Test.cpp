// Oynanış testi 4. tur: oyuncuda skill yok (sadece kombolar), üçlü dürtme kalktı,
// oyuncunun vuruşları boss'un saldırı hazırlığını bozmaz.

#include "Abilities/SLMeleeAttackAbility.h"
#include "Animation/AnimMontage.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLPlaytestRound4Helpers
{
	constexpr EAutomationTestFlags Round4TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	const TCHAR* Round4StabAnimPath = TEXT("/Game/SoulsLike/Animations/OneHand/AS_Enemy_ThreeStab.AS_Enemy_ThreeStab");

	const UAnimSequenceBase* Round4FirstAnim(const UAnimMontage* Montage)
	{
		if (!Montage || Montage->SlotAnimTracks.IsEmpty() || Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty()) return nullptr;
		return Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference();
	}

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLPlayerHasNoSkills, "SoulsLike.Player.Round4.OnlyCombos",
	SLPlaytestRound4Helpers::Round4TestFlags)
bool FSLPlayerHasNoSkills::RunTest(const FString& Parameters)
{
	const UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	const ASLPlayerCharacter* Player = PlayerClass ? PlayerClass->GetDefaultObject<ASLPlayerCharacter>() : nullptr;
	if (!TestNotNull(TEXT("BP_SLPlayer"), Player)) return false;
	// Zincir sonu tık, F F F ve sağ tık akorları skill açmasın: kapanış ağır vuruş olarak kalır
	TestEqual(TEXT("kombo kapanış skili yok"), Player->GetSkillCount(), 0);
	TestTrue(TEXT("F F F skili yok"), Player->GetHeavyChainSkill() == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEnemyNoThreeStab, "SoulsLike.Enemy.Round4.NoThreeStab",
	SLPlaytestRound4Helpers::Round4TestFlags)
bool FSLEnemyNoThreeStab::RunTest(const FString& Parameters)
{
	using namespace SLPlaytestRound4Helpers;
	const TCHAR* Abilities[] = {
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Enemy_1H_Light.GA_Enemy_1H_Light_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Light.GA_Boss_Light_C"),
	};
	for (const TCHAR* Path : Abilities)
	{
		const UClass* Class = LoadClass<USLMeleeAttackAbility>(nullptr, Path);
		const USLMeleeAttackAbility* Ability = Class ? Class->GetDefaultObject<USLMeleeAttackAbility>() : nullptr;
		if (!TestNotNull(Path, Ability)) return false;
		TArray<FSLAttackStep> All = Ability->GetSteps();
		All.Append(Ability->GetExtraChainSteps());
		const bool bHasStab = All.ContainsByPredicate([](const FSLAttackStep& Step)
		{
			const UAnimSequenceBase* Anim = Round4FirstAnim(Step.Montage);
			return Anim && Anim->GetPathName() == Round4StabAnimPath;
		});
		TestFalse(*FString::Printf(TEXT("%s üçlü dürtme yok"), Path), bHasStab);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossSkillArmor, "SoulsLike.Enemy.Round4.HitsDoNotBreakBossAttack",
	SLPlaytestRound4Helpers::Round4TestFlags)
bool FSLBossSkillArmor::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	UClass* GruntClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy.BP_SLEnemy_C"));
	UClass* IaiClass = LoadClass<UGameplayAbility>(nullptr, TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Iai.GA_Boss_Iai_C"));
	UClass* LightClass = LoadClass<UGameplayAbility>(nullptr, TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Enemy_1H_Light.GA_Enemy_1H_Light_C"));
	if (!TestTrue(TEXT("sınıflar"), BossClass && GruntClass && IaiClass && LightClass)) return false;

	ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	ASLEnemyCharacter* Grunt = World.Get()->SpawnActor<ASLEnemyCharacter>(GruntClass, FVector(0, 400, 100), FRotator::ZeroRotator, Params);
	if (!TestTrue(TEXT("boss ve er"), Boss && Grunt)) return false;
	UAbilitySystemComponent* BossASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	UAbilitySystemComponent* GruntASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Grunt);
	BossASC->InitAbilityActorInfo(Boss, Boss);
	GruntASC->InitAbilityActorInfo(Grunt, Grunt);
	Boss->GetMesh()->InitAnim(true);
	Grunt->GetMesh()->InitAnim(true);

	TestFalse(TEXT("boşta boss itilebilir"), Boss->IsArmoredMidAttack());

	// Boss skili (hazırlık dahil): vuruş onu itmez, dondurmaz
	const FGameplayAbilitySpecHandle Iai = BossASC->GiveAbility(FGameplayAbilitySpec(IaiClass));
	TestTrue(TEXT("Iai başladı"), BossASC->TryActivateAbility(Iai));
	TestTrue(TEXT("skil sırasında boss zırhlı"), Boss->IsArmoredMidAttack());

	// Sıradan düşman zırhsız: vurunca saldırısı kesilir (souls tarzı)
	const FGameplayAbilitySpecHandle Light = GruntASC->GiveAbility(FGameplayAbilitySpec(LightClass));
	GruntASC->TryActivateAbility(Light);
	TestFalse(TEXT("sıradan düşman zırhsız"), Grunt->IsArmoredMidAttack());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSmoothAttackTransitions, "SoulsLike.Content.Round4.SmoothAttackTransitions",
	SLPlaytestRound4Helpers::Round4TestFlags)
bool FSLSmoothAttackTransitions::RunTest(const FString& Parameters)
{
	// Saldırılar duruşa yumuşak döner (doğrusal değil, eğrili geçiş; en az 0.3 sn), boss skilleri dahil
	const TCHAR* Abilities[] = {
		TEXT("/Game/SoulsLike/GAS/Ability/GA_1H_LightAttack.GA_1H_LightAttack_C"),
		TEXT("/Game/SoulsLike/GAS/Ability/GA_1H_HeavyAttack.GA_1H_HeavyAttack_C"),
		TEXT("/Game/SoulsLike/GAS/Ability/GA_1H_DashAttack.GA_1H_DashAttack_C"),
		TEXT("/Game/SoulsLike/GAS/Ability/GA_Player_LeapSlash.GA_Player_LeapSlash_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Flurry.GA_Boss_Flurry_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Iai.GA_Boss_Iai_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Skill6.GA_Boss_Skill6_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Skill9.GA_Boss_Skill9_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Skill11.GA_Boss_Skill11_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_AirSlam.GA_Boss_AirSlam_C"),
	};
	int32 Checked = 0;
	for (const TCHAR* Path : Abilities)
	{
		const UClass* Class = LoadClass<USLMeleeAttackAbility>(nullptr, Path);
		const USLMeleeAttackAbility* Ability = Class ? Class->GetDefaultObject<USLMeleeAttackAbility>() : nullptr;
		if (!TestNotNull(Path, Ability)) continue;
		TArray<FSLAttackStep> All = Ability->GetSteps();
		All.Append(Ability->GetExtraChainSteps());
		for (const FSLAttackStep& Step : All)
		{
			const UAnimMontage* M = Step.Montage;
			if (!M) continue;
			++Checked;
			// Son vuruş klibin sonuna yakınsa çıkış onu kesmeyecek kadar kısa kalır
			float LastHitEnd = 0.f;
			for (const FAnimNotifyEvent& Notify : M->Notifies)
			{
				if (Cast<USLAnimNotifyState_WeaponTrace>(Notify.NotifyStateClass)) LastHitEnd = FMath::Max(LastHitEnd, Notify.GetEndTriggerTime());
			}
			const float MinOut = FMath::Min(0.3f, M->GetPlayLength() - LastHitEnd - 0.02f);
			TestTrue(*FString::Printf(TEXT("%s çıkış en az %.2f sn (%.2f)"), *M->GetName(), MinOut, M->BlendOut.GetBlendTime()), M->BlendOut.GetBlendTime() >= MinOut - KINDA_SMALL_NUMBER);
			TestTrue(*FString::Printf(TEXT("%s çıkış eğrili"), *M->GetName()), M->BlendOut.GetBlendOption() != EAlphaBlendOption::Linear);
			TestTrue(*FString::Printf(TEXT("%s giriş eğrili"), *M->GetName()), M->BlendIn.GetBlendOption() != EAlphaBlendOption::Linear);
		}
	}
	TestTrue(TEXT("montajlar bulundu"), Checked > 20);
	return true;
}

#endif
