// PBZ gardı (Sha-Chi): oyuncunun bloğu da parry'si de saldıranın gardını eritir; gard kendiliğinden dolmaz.

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLAttributeSet.h"
#include "AI/SLEnemyBrainComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Misc/AutomationTest.h"
#include "SLGameplayTags.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLGuardDrainTestHelpers
{
	constexpr EAutomationTestFlags GuardDrainTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	struct FGuardDuel
	{
		ASLCharacterBase* Player = nullptr;
		ASLEnemyCharacter* Boss = nullptr;
		UAbilitySystemComponent* PlayerASC = nullptr;
		UAbilitySystemComponent* BossASC = nullptr;
	};

	// Oyuncu orijinde +X'e bakar ve bloklar, boss önünde ona bakar; gard 100
	bool SpawnGuardDuel(UWorld* World, FGuardDuel& Out)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		UClass* PlayerClass = LoadClass<ASLCharacterBase>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
		UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
		Out.Player = PlayerClass ? World->SpawnActor<ASLCharacterBase>(PlayerClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
		Out.Boss = BossClass ? World->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(200, 0, 100), FRotator(0, 180, 0), Params) : nullptr;
		if (!Out.Player || !Out.Boss) return false;
		Out.PlayerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Out.Player);
		Out.BossASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Out.Boss);
		Out.PlayerASC->InitAbilityActorInfo(Out.Player, Out.Player);
		Out.BossASC->InitAbilityActorInfo(Out.Boss, Out.Boss);
		for (UAbilitySystemComponent* ASC : { Out.PlayerASC, Out.BossASC })
		{
			for (const FGameplayAttribute& Attribute : { USLAttributeSet::GetMaxFocusAttribute(), USLAttributeSet::GetFocusAttribute(),
				USLAttributeSet::GetMaxStaminaAttribute(), USLAttributeSet::GetStaminaAttribute(),
				USLAttributeSet::GetMaxGuardAttribute(), USLAttributeSet::GetGuardAttribute() })
			{
				ASC->SetNumericAttributeBase(Attribute, 100.f);
			}
		}
		Out.PlayerASC->SetLooseGameplayTagCount(SLGameplayTags::State_Blocking, 1);
		return true;
	}

	float BossGuard(const FGuardDuel& Duel)
	{
		return Duel.BossASC->GetNumericAttribute(USLAttributeSet::GetGuardAttribute());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardBlockDrainsAttacker, "SoulsLike.Combat.Guard.PlayerBlockDrainsAttacker",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardBlockDrainsAttacker::RunTest(const FString& Parameters)
{
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	TestTrue(TEXT("blok gardı bir parry'den az eritir"), Feel->BlockGuardDamageLight > 0.f
		&& Feel->BlockGuardDamageHeavy > Feel->BlockGuardDamageLight && Feel->BlockGuardDamageHeavy < Feel->ParryGuardDamage);

	TestTrue(TEXT("hafif bloklandı"), Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Light) == ESLHitResult::Blocked);
	TestEqual(TEXT("hafif blok boss gardını eritir"), BossGuard(Duel), 100.f - Feel->BlockGuardDamageLight, 0.01f);

	TestTrue(TEXT("ağır bloklandı"), Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Heavy) == ESLHitResult::Blocked);
	TestEqual(TEXT("ağır blok daha çok eritir"), BossGuard(Duel),
		100.f - Feel->BlockGuardDamageLight - Feel->BlockGuardDamageHeavy, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardBlockBreaksAttacker, "SoulsLike.Combat.Guard.BlockToZeroStaggersAttacker",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardBlockBreaksAttacker::RunTest(const FString& Parameters)
{
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	Duel.BossASC->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), 1.f);

	TestTrue(TEXT("oyuncu yine bloklar"), Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Light) == ESLHitResult::Blocked);
	TestTrue(TEXT("gardı biten boss sendeler"), Duel.BossASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));
	TestFalse(TEXT("oyuncu sendelemez"), Duel.PlayerASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardNoRegen, "SoulsLike.Combat.Guard.EnemyGuardNeverRefills",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardNoRegen::RunTest(const FString& Parameters)
{
	for (const TCHAR* Path : { TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"),
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy.BP_SLEnemy_C") })
	{
		const UClass* Class = LoadClass<ASLEnemyCharacter>(nullptr, Path);
		const ASLEnemyCharacter* CDO = Class ? Class->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
		if (!TestNotNull(Path, CDO)) continue;
		TestTrue(FString::Printf(TEXT("%s gard barlı"), Path), CDO->UsesGuardBar());
		TestFalse(FString::Printf(TEXT("%s gardı kendiliğinden dolmaz"), Path), CDO->RegeneratesGuard());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardOwnBlockKeeps, "SoulsLike.Combat.Guard.OwnBlockKeepsGuard",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardOwnBlockKeeps::RunTest(const FString& Parameters)
{
	// Sha Chi yalnızca oyuncunun blok/parry'siyle erir: boss kendi bloğunda kaybetmez
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	Duel.BossASC->SetLooseGameplayTagCount(SLGameplayTags::State_Blocking, 1);
	TestTrue(TEXT("boss bloklar"), Duel.Boss->ResolveHit(Duel.Player, ESLAttackType::Heavy) == ESLHitResult::Blocked);
	TestEqual(TEXT("kendi bloğu gardı eritmez"), BossGuard(Duel), 100.f, 0.01f);
	Duel.BossASC->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), 1.f);
	TestTrue(TEXT("az gardla da kırılmaz"), Duel.Boss->ResolveHit(Duel.Player, ESLAttackType::Heavy) == ESLHitResult::Blocked);
	TestFalse(TEXT("sendelemez"), Duel.BossASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));
	return true;
}

namespace SLGuardDrainTestHelpers
{
	// Gardı 1 olan boss'u oyuncunun bloğuyla tüketir
	bool ExhaustBoss(FAutomationTestBase& Test, FGuardDuel& Duel)
	{
		Duel.BossASC->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), 1.f);
		Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Light);
		return Test.TestTrue(TEXT("boss tükendi"), Duel.Boss->IsExhausted());
	}

	bool BossStaggered(const FGuardDuel& Duel)
	{
		return Duel.BossASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardExhaustRate, "SoulsLike.Combat.Guard.ExhaustRefillRate",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardExhaustRate::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("5 sn'de dolar"), ASLCharacterBase::ExhaustRefillPerSecond(100.f, 5.f), 20.f, 0.001f);
	TestEqual(TEXT("0 süre: taban 0.1 sn"), ASLCharacterBase::ExhaustRefillPerSecond(100.f, 0.f), 1000.f, 0.01f);
	TestEqual(TEXT("varsayılan dolum 8 sn"), GetDefault<USLCombatFeelSettings>()->ShaChiExhaustRefillTime, 8.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardExhaustedUntilRefilled, "SoulsLike.Combat.Guard.ExhaustedUntilRefilled",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardExhaustedUntilRefilled::RunTest(const FString& Parameters)
{
	// Sha Chi 0: boss dolana kadar sendeler, dolunca normale döner
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	if (!ExhaustBoss(*this, Duel)) return false;
	TestTrue(TEXT("sendeler"), BossStaggered(Duel));
	TestTrue(TEXT("gard sıfırdan başlar"), BossGuard(Duel) < 1.f);

	const float RefillTime = GetDefault<USLCombatFeelSettings>()->ShaChiExhaustRefillTime;
	Duel.Boss->AdvanceExhaustion(RefillTime * 0.5f);
	TestEqual(TEXT("yarıda yarı dolu"), BossGuard(Duel), 50.f, 0.5f);
	TestTrue(TEXT("hâlâ sendeliyor (1.5 sn'lik kısa sendeleme değil)"), BossStaggered(Duel));

	Duel.Boss->AdvanceExhaustion(RefillTime * 0.5f + 0.1f);
	TestEqual(TEXT("doldu"), BossGuard(Duel), 100.f, 0.01f);
	TestFalse(TEXT("tükenme bitti"), Duel.Boss->IsExhausted());
	TestFalse(TEXT("normale döndü"), BossStaggered(Duel));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardEnemyNoKnockdown, "SoulsLike.Combat.Guard.EnemyNeverKnockedDown",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardEnemyNoKnockdown::RunTest(const FString& Parameters)
{
	// Düşman yere düşmez: sersemken ağır vuruş düz isabettir, sersemlik sürer
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	if (!ExhaustBoss(*this, Duel)) return false;
	TestTrue(TEXT("ağır vuruş yere düşürmez"), Duel.Boss->ResolveHit(Duel.Player, ESLAttackType::Heavy) == ESLHitResult::Hit);
	TestTrue(TEXT("tükenme sürer"), Duel.Boss->IsExhausted());
	TestTrue(TEXT("sendelemeye devam"), BossStaggered(Duel));
	TestFalse(TEXT("yerde değil"), Duel.BossASC->HasMatchingGameplayTag(SLGameplayTags::State_Down));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardRecoveryHoldsAttack, "SoulsLike.Combat.Guard.RecoveryWaitsBeforeAttacking",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardRecoveryHoldsAttack::RunTest(const FString& Parameters)
{
	// Sha Chi dolunca boss hemen saldırmaz: geri atılır, bir süre bekler (oyuncu görsün)
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	if (!ExhaustBoss(*this, Duel)) return false;
	Duel.Boss->AdvanceExhaustion(60.f);
	TestFalse(TEXT("toparlandı"), Duel.Boss->IsExhausted());
	const USLEnemyBrainComponent* Brain = Duel.Boss->GetBrain();
	if (!TestNotNull(TEXT("beyin"), Brain)) return false;
	TestTrue(FString::Printf(TEXT("saldırı bekler (%.2f sn)"), Brain->GetSecondsUntilNextAttack()), Brain->GetSecondsUntilNextAttack() >= 1.f);
	TestTrue(TEXT("geri atılma istendi"), Brain->WasRecoveryRetreatRequested());
	TestTrue(TEXT("beklerken uzak durur"), Brain->IsKeepingDistance());
	TestTrue(TEXT("atılma kesiği menzilinin dışında bekler"), Brain->GetRecoveryKeepDistance() > 750.f);
	TestTrue(TEXT("oyuncu uzak duran bossa atılmaz"), Duel.Boss->IsKeepingDistance());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardExhaustNoRedrain, "SoulsLike.Combat.Guard.ExhaustNotRestartedByDrain",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardExhaustNoRedrain::RunTest(const FString& Parameters)
{
	// Tükenmişken blok/parry dolumu geri almaz
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	if (!ExhaustBoss(*this, Duel)) return false;
	Duel.Boss->AdvanceExhaustion(2.f);
	const float Before = BossGuard(Duel);
	Duel.Player->ResolveHit(Duel.Boss, ESLAttackType::Heavy);
	TestEqual(TEXT("erimez"), BossGuard(Duel), Before, 0.01f);
	TestTrue(TEXT("tükenme sürer"), Duel.Boss->IsExhausted());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardBlueParryShort, "SoulsLike.Combat.Guard.BlueParryShortStagger",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardBlueParryShort::RunTest(const FString& Parameters)
{
	// Mavi parry: kısa ceza sendelemesi + Sha Chi erimesi; tek parry'de tükenmez
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	Duel.Boss->ReceiveParried(Duel.Player, ESLAttackColor::Blue);
	TestTrue(TEXT("sendeler"), BossStaggered(Duel));
	TestEqual(TEXT("mavi parry gardı çok eritir"), BossGuard(Duel), 100.f - GetDefault<USLCombatFeelSettings>()->BlueParryGuardDamage, 0.01f);
	TestFalse(TEXT("tükenmez"), Duel.Boss->IsExhausted());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardParryKeepsExhaustion, "SoulsLike.Combat.Guard.ParryDuringExhaustionKeepsStagger",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardParryKeepsExhaustion::RunTest(const FString& Parameters)
{
	// Tükenmiş boss'a mavi parry: kısa sendeleme penceresi bitince de boss Sha Chi dolana kadar sendeli kalır
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	if (!ExhaustBoss(*this, Duel)) return false;
	// Parry dolum adımlarının arasına düşsün: iki sayaç aynı karede bitip açığı gizlemesin
	World.Advance(0.05f, 0.05f);
	Duel.Boss->ReceiveParried(Duel.Player, ESLAttackColor::Blue);

	constexpr float Step = 1.f / 30.f;
	const float Limit = GetDefault<USLCombatFeelSettings>()->ShaChiExhaustRefillTime + 1.f;
	for (float T = 0.f; T < Limit && Duel.Boss->IsExhausted(); T += Step)
	{
		World.Advance(Step, Step);
		if (Duel.Boss->IsExhausted() && !BossStaggered(Duel))
		{
			AddError(FString::Printf(TEXT("tükenmişken sendeleme düştü (t=%.2f)"), T + Step));
			return false;
		}
	}
	TestFalse(TEXT("dolunca toparlanır"), Duel.Boss->IsExhausted());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardBreakValues, "SoulsLike.Combat.Guard.PbzBreakValues",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardBreakValues::RunTest(const FString& Parameters)
{
	// 100'lük Sha Chi: iki mavi parry + bir kırmızı kaçış kırar; blok ve vuruşlar da aşındırır
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	TestEqual(TEXT("hafif blok"), Feel->BlockGuardDamageLight, 15.f);
	TestEqual(TEXT("ağır blok"), Feel->BlockGuardDamageHeavy, 25.f);
	TestEqual(TEXT("renksiz parry"), Feel->ParryGuardDamage, 35.f);
	TestEqual(TEXT("mavi parry"), Feel->BlueParryGuardDamage, 50.f);
	TestEqual(TEXT("kırmızıdan kaçış"), Feel->RedEvadeGuardDamage, 60.f);
	TestEqual(TEXT("kaçış sendelemesi"), Feel->RedEvadeStaggerDuration, 2.f);
	TestEqual(TEXT("hafif vuruş"), Feel->HitGuardDamageLight, 3.f);
	TestEqual(TEXT("ağır vuruş"), Feel->HitGuardDamageHeavy, 6.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardRedEvade, "SoulsLike.Combat.Guard.RedEvadeDrainsAndStaggers",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardRedEvade::RunTest(const FString& Parameters)
{
	// Kırmızıdan tam zamanında kaçış: boss'un Sha Chi'si erir ve kısa sendeler
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	Duel.Boss->ReceiveEvaded(Duel.Player);
	TestEqual(TEXT("gard erir"), BossGuard(Duel), 100.f - Feel->RedEvadeGuardDamage, 0.01f);
	TestTrue(TEXT("sendeler"), BossStaggered(Duel));
	TestFalse(TEXT("tükenmez"), Duel.Boss->IsExhausted());
	World.Advance(Feel->RedEvadeStaggerDuration + 0.1f);
	TestFalse(TEXT("kısa sürer"), BossStaggered(Duel));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardHitChips, "SoulsLike.Combat.Guard.PlayerHitsChipGuard",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardHitChips::RunTest(const FString& Parameters)
{
	// PBZ: bloklanmayan vuruşlar da Sha Chi'yi aşındırır; düşmanın vuruşu oyuncuda bir şey eritmez
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	TestTrue(TEXT("hafif isabet"), Duel.Boss->ResolveHit(Duel.Player, ESLAttackType::Light) == ESLHitResult::Hit);
	TestEqual(TEXT("hafif aşındırır"), BossGuard(Duel), 100.f - Feel->HitGuardDamageLight, 0.01f);
	TestTrue(TEXT("ağır isabet"), Duel.Boss->ResolveHit(Duel.Player, ESLAttackType::Heavy) == ESLHitResult::Hit);
	TestEqual(TEXT("ağır daha çok"), BossGuard(Duel), 100.f - Feel->HitGuardDamageLight - Feel->HitGuardDamageHeavy, 0.01f);

	// Son vuruş gardı bitirirse boss tükenir
	Duel.BossASC->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), 2.f);
	Duel.Boss->ResolveHit(Duel.Player, ESLAttackType::Light);
	TestTrue(TEXT("vuruşla da tükenir"), Duel.Boss->IsExhausted());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGuardEndExhaustion, "SoulsLike.Combat.Guard.EndExhaustionRefills",
	SLGuardDrainTestHelpers::GuardDrainTestFlags)
bool FSLGuardEndExhaustion::RunTest(const FString& Parameters)
{
	// İnfazdan sonra: kırılma başına bir infaz, boss Sha Chi'si dolu ve sendelemeden çıkmış olarak döner
	using namespace SLGuardDrainTestHelpers;
	FSLTestWorld World;
	FGuardDuel Duel;
	if (!TestTrue(TEXT("düello"), SpawnGuardDuel(World.Get(), Duel))) return false;
	Duel.Boss->DrainGuard(1000.f, Duel.Player);
	if (!TestTrue(TEXT("boss tükendi"), Duel.Boss->IsExhausted())) return false;

	Duel.Boss->EndExhaustion();
	TestFalse(TEXT("tükenme bitti"), Duel.Boss->IsExhausted());
	TestEqual(TEXT("Sha Chi dolu"), BossGuard(Duel), 100.f, 0.01f);
	TestFalse(TEXT("sendeleme bitti"), Duel.BossASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));

	Duel.Boss->EndExhaustion();   // tükenmemişken: bir şey değişmez
	TestEqual(TEXT("ikinci çağrı zararsız"), BossGuard(Duel), 100.f, 0.01f);
	return true;
}

#endif
