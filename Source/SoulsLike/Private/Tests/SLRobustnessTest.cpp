// Kod taramasında bulunan köşe durumları: kesilen iz, ölümde kılıç parlaması, havada ölüm, ağır çekim sahipliği.

#include "Abilities/SLEvadeSlashAbility.h"
#include "AbilitySystemComponent.h"
#include "AI/SLEnemyBrainComponent.h"
#include "AIController.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "Combat/SLCinematicSubsystem.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Combat/SLPresentationSettings.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLRobustnessTestHelpers
{
	constexpr EAutomationTestFlags RobustnessFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	template <typename T>
	T* SpawnRobustnessActor(UWorld* World, const TCHAR* Path, const FVector& Location)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		UClass* Class = LoadClass<T>(nullptr, Path);
		return Class ? World->SpawnActor<T>(Class, Location, FRotator::ZeroRotator, Params) : nullptr;
	}

	ASLEnemyCharacter* SpawnRobustnessBoss(UWorld* World, const FVector& Location)
	{
		return SpawnRobustnessActor<ASLEnemyCharacter>(World,
			TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"), Location);
	}

	ASLPlayerCharacter* SpawnRobustnessPlayer(UWorld* World, const FVector& Location)
	{
		return SpawnRobustnessActor<ASLPlayerCharacter>(World, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"), Location);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLTraceStopsWhenCut, "SoulsLike.Robustness.TraceStopsWhenAttackIsCut",
	SLRobustnessTestHelpers::RobustnessFlags)
bool FSLTraceStopsWhenCut::RunTest(const FString& Parameters)
{
	using namespace SLRobustnessTestHelpers;
	FSLTestWorld World;
	ASLEnemyCharacter* Attacker = SpawnRobustnessBoss(World.Get(), FVector(0, 0, 500));
	if (!TestNotNull(TEXT("saldıran"), Attacker)) return false;
	USLCombatComponent* Combat = Attacker->FindComponentByClass<USLCombatComponent>();
	Attacker->DispatchBeginPlay();   // test dünyası kendiliğinden başlatmaz: kılıç izi tick'te yürür
	Attacker->GetCharacterMovement()->DisableMovement();
	ASLPlayerCharacter* Victims[] = { SpawnRobustnessPlayer(World.Get(), FVector(2000, 0, 500)),
		SpawnRobustnessPlayer(World.Get(), FVector(3000, 0, 500)) };
	for (ASLPlayerCharacter* Victim : Victims) Victim->GetCharacterMovement()->DisableMovement();
	World.Advance(0.1f);

	// İki kurban da kılıcın üstünde: ilk vuruş saldırıyı keserse (parry) ikincisi vurulmamalı
	FVector Blade, Direction;
	if (!TestTrue(TEXT("kılıç"), Combat && Combat->GetBladePoint(0.5f, Blade, Direction))) return false;
	for (ASLPlayerCharacter* Victim : Victims) Victim->SetActorLocation(Blade);
	World.Advance(0.04f);
	int32 Hits = 0;
	Combat->OnWeaponHit.AddLambda([&Hits, Combat](AActor*, const FHitResult&)
	{
		++Hits;
		Combat->EndWeaponTrace();
	});
	Combat->BeginWeaponTrace(30.f);
	World.Advance(0.1f);
	TestEqual(TEXT("kesilen kılıç yalnızca bir kişiye değer"), Hits, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDeathClearsGlow, "SoulsLike.Robustness.DeathClearsWeaponGlow",
	SLRobustnessTestHelpers::RobustnessFlags)
bool FSLDeathClearsGlow::RunTest(const FString& Parameters)
{
	using namespace SLRobustnessTestHelpers;
	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SpawnRobustnessBoss(World.Get(), FVector(0, 0, 500));
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	USLCombatComponent* Combat = Boss->FindComponentByClass<USLCombatComponent>();
	UMaterialInterface* Base = UMaterial::GetDefaultMaterial(MD_Surface);

	// Faz 2 kaplamasının üstüne uçan kılıç kırmızısı; boss o sırada ölür
	Boss->GetWeaponMesh()->SetOverlayMaterial(UMaterialInstanceDynamic::Create(Base, Boss));
	Combat->SetWeaponGlow(UMaterialInstanceDynamic::Create(Base, Boss), 0.3f);
	Boss->DieByFinisher(nullptr, nullptr);
	TestNull(TEXT("ölünce kılıç söner"), Boss->GetWeaponMesh()->GetOverlayMaterial());
	World.Advance(2.f);
	TestNull(TEXT("süre dolunca da geri yanmaz"), Boss->GetWeaponMesh()->GetOverlayMaterial());
	UGameplayStatics::SetGlobalTimeDilation(World.Get(), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDeathInAirFalls, "SoulsLike.Robustness.DyingInTheAirFalls",
	SLRobustnessTestHelpers::RobustnessFlags)
bool FSLDeathInAirFalls::RunTest(const FString& Parameters)
{
	using namespace SLRobustnessTestHelpers;
	FSLTestWorld World;
	ASLPlayerCharacter* Player = SpawnRobustnessPlayer(World.Get(), FVector(0, 0, 500));
	if (!TestNotNull(TEXT("oyuncu"), Player)) return false;
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	Player->DieByFinisher(nullptr, nullptr);
	TestTrue(TEXT("ceset havada asılı kalmaz"), Player->GetCharacterMovement()->IsFalling());

	// Yere değince hareket ve çarpışma kapanır
	Player->Landed(FHitResult());
	TestTrue(TEXT("yerde hareket biter"), Player->GetCharacterMovement()->MovementMode == MOVE_None);
	TestFalse(TEXT("yerde çarpışma yok"), Player->GetActorEnableCollision() && Player->GetRootComponent()->IsCollisionEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLDefeatOwnsSlowMotion, "SoulsLike.Robustness.DefeatKeepsSlowMotion",
	SLRobustnessTestHelpers::RobustnessFlags)
bool FSLDefeatOwnsSlowMotion::RunTest(const FString& Parameters)
{
	using namespace SLRobustnessTestHelpers;
	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SpawnRobustnessBoss(World.Get(), FVector(0, 0, 500));
	USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(World.Get());
	USLCinematicSubsystem* Cinematics = USLCinematicSubsystem::Get(World.Get());
	if (!TestTrue(TEXT("sistemler"), Boss && Moments && Cinematics)) return false;

	// Dövüş anının bekleyen yavaşlaması zafer ağır çekimini ezmez, erken bitirmez
	Moments->PlayAttackFlashMoment();
	Cinematics->PlayBossDefeat(Boss);
	const float Defeat = GetDefault<USLPresentationSettings>()->DefeatDilation;
	World.Advance(0.2f);
	TestEqual(TEXT("başta zafer yavaşlığı"), UGameplayStatics::GetGlobalTimeDilation(World.Get()), Defeat, 0.001f);
	World.Advance(0.6f);
	TestEqual(TEXT("an bitse de sürer"), UGameplayStatics::GetGlobalTimeDilation(World.Get()), Defeat, 0.001f);
	UGameplayStatics::SetGlobalTimeDilation(World.Get(), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeSlashKeepsLock, "SoulsLike.Robustness.FailedEvadeSlashKeepsInputLock",
	SLRobustnessTestHelpers::RobustnessFlags)
bool FSLEvadeSlashKeepsLock::RunTest(const FString& Parameters)
{
	using namespace SLRobustnessTestHelpers;
	FSLTestWorld World;
	ASLPlayerCharacter* Player = SpawnRobustnessPlayer(World.Get(), FVector(0, 0, 500));
	AAIController* Controller = World.Get()->SpawnActor<AAIController>();
	if (!TestTrue(TEXT("oyuncu"), Player && Controller)) return false;
	Controller->Possess(Player);
	UAbilitySystemComponent* ASC = CastChecked<IAbilitySystemInterface>(Player)->GetAbilitySystemComponent();
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLEvadeSlashAbility::StaticClass(), 1));

	// Başka bir sahne girdiyi kilitledi; hedefsiz başlayan karşı kesik hemen biter ve o kilidi açmamalı
	Controller->SetIgnoreMoveInput(true);
	ASC->TryActivateAbility(Handle);
	TestTrue(TEXT("kilit duruyor"), Controller->IsMoveInputIgnored());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSingleAttackEndsRecovery, "SoulsLike.Robustness.SingleAttackEndsRecoveryWait",
	SLRobustnessTestHelpers::RobustnessFlags)
bool FSLSingleAttackEndsRecovery::RunTest(const FString& Parameters)
{
	using namespace SLRobustnessTestHelpers;
	FSLTestWorld World;
	ASLEnemyCharacter* Enemy = SpawnRobustnessBoss(World.Get(), FVector(0, 0, 500));
	USLEnemyBrainComponent* Brain = Enemy ? Enemy->GetBrain() : nullptr;
	if (!TestNotNull(TEXT("beyin"), Brain)) return false;
	Brain->NotifyRecoveredFromExhaustion();
	Brain->NotifyAttackStarted();
	TestFalse(TEXT("tek saldırı da toparlanma beklemesini bitirir"), Brain->WasRecoveryRetreatRequested());
	return true;
}

#endif
