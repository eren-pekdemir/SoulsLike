// Saldırıp geri sekme: bazı seriler bitince boss havalanarak geriye sıçrar (PBZ).

#include "Abilities/SLRetreatHopAbility.h"
#include "AI/SLBossRules.h"
#include "AI/SLEnemyBrainComponent.h"
#include "AI/SLMoveSet.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Characters/SLEnemyCharacter.h"
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SLTestWorld.h"
#include "Animation/AnimInstance.h"
#include "Combat/SLGhostTrailActor.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRetreatRule, "SoulsLike.Boss.Rules.RetreatWhenRollBelowChance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLRetreatRule::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("zar şansın altında: sekiyor"), SLBossRules::ShouldRetreat(0.5f, 0.2f));
	TestFalse(TEXT("zar şansın üstünde: kalıyor"), SLBossRules::ShouldRetreat(0.5f, 0.7f));
	TestFalse(TEXT("şans 0: hiç sekmez"), SLBossRules::ShouldRetreat(0.f, 0.f));
	TestTrue(TEXT("şans 1: hep seker"), SLBossRules::ShouldRetreat(1.f, 0.999f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRetreatContent, "SoulsLike.Boss.Content.RetreatHopReady",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLRetreatContent::RunTest(const FString& Parameters)
{
	const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	const ASLEnemyCharacter* Boss = BossClass ? BossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
	if (!TestNotNull(TEXT("boss"), Boss)) return false;

	const USLRetreatHopAbility* Hop = nullptr;
	for (const TSubclassOf<UGameplayAbility>& Ability : Boss->GetStartupAbilities())
	{
		if (Ability && Ability->IsChildOf<USLRetreatHopAbility>()) Hop = Ability->GetDefaultObject<USLRetreatHopAbility>();
	}
	if (!TestNotNull(TEXT("boss'ta geri sekme yeteneği var"), Hop)) return false;
	const UAnimMontage* Montage = Hop->GetHopMontage();
	if (!TestNotNull(TEXT("sekme animasyonu var"), Montage)) return false;
	TestTrue(TEXT("animasyon karakteri geriye taşıyor (root motion)"), Montage->HasRootMotion());

	const USLMoveSet* MoveSet = Boss->GetBrain() ? Boss->GetBrain()->GetMoveSet() : nullptr;
	if (!TestNotNull(TEXT("boss seri listesi"), MoveSet)) return false;
	int32 Retreating = 0;
	for (const FSLAttackString& String : MoveSet->Strings)
	{
		if (String.RetreatChance > 0.f) ++Retreating;
	}
	TestTrue(*FString::Printf(TEXT("en az 2 seri geri sekmeyle bitebilir (%d)"), Retreating), Retreating >= 2);
	TestTrue(TEXT("ama hepsi değil: açılış penceresi de kalsın"), Retreating < MoveSet->Strings.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRetreatFacing, "SoulsLike.Boss.Rules.RetreatHopFacesTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLRetreatFacing::RunTest(const FString& Parameters)
{
	// Geriye sekerken yüzü oyuncuya dönük: kendisi tam ters yöne sıçrar, indiğinde oyuncuya bakar
	TestEqual(TEXT("oyuncu +Y'de"), USLRetreatHopAbility::FacingYaw(FVector::ZeroVector, FVector(0, 500, 0), 0.f), 90.f, 0.01f);
	TestEqual(TEXT("oyuncu -X'te"), FMath::Abs(USLRetreatHopAbility::FacingYaw(FVector::ZeroVector, FVector(-500, 0, 50), 0.f)), 180.f, 0.01f);
	TestEqual(TEXT("üst üste: yön korunur"), USLRetreatHopAbility::FacingYaw(FVector::ZeroVector, FVector::ZeroVector, 37.f), 37.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRetreatFarther, "SoulsLike.Boss.Content.RetreatHopGoesFar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLRetreatFarther::RunTest(const FString& Parameters)
{
	const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	const ASLEnemyCharacter* Boss = BossClass ? BossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	const USLRetreatHopAbility* Hop = nullptr;
	for (const TSubclassOf<UGameplayAbility>& Ability : Boss->GetStartupAbilities())
	{
		if (Ability && Ability->IsChildOf<USLRetreatHopAbility>()) Hop = Ability->GetDefaultObject<USLRetreatHopAbility>();
	}
	if (!TestNotNull(TEXT("geri sekme"), Hop)) return false;
	// Jump B kendi başına ~2,7 m geri gider; oyuncunun dibine düşmesin diye en az ~5 m
	// Gerçek sıçrayış: havalanır, 7-8 m geri gider, yere iner
	TestTrue(*FString::Printf(TEXT("7-8 m geri (%.0f cm)"), Hop->GetHopDistance()),
		Hop->GetHopDistance() >= 700.f && Hop->GetHopDistance() <= 850.f);
	TestTrue(*FString::Printf(TEXT("havada görünür süre (%.2f sn)"), Hop->GetHopAirTime()),
		Hop->GetHopAirTime() >= 0.5f && Hop->GetHopAirTime() <= 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRetreatLanding, "SoulsLike.Boss.Rules.RetreatHopLandsAwayFromTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLRetreatLanding::RunTest(const FString& Parameters)
{
	// Oyuncunun tam tersine, aynı zemin seviyesine iner
	const FVector Land = USLRetreatHopAbility::HopLandingPoint(FVector(0, 0, 90), FVector(300, 0, 150), 750.f, FVector(1, 0, 0));
	TestEqual(TEXT("oyuncudan uzağa"), Land, FVector(-750, 0, 90), 0.1f);
	// Hedef yoksa ya da üst üsteyse yüzünün tersine
	const FVector Back = USLRetreatHopAbility::HopLandingPoint(FVector::ZeroVector, FVector::ZeroVector, 750.f, FVector(0, 1, 0));
	TestEqual(TEXT("yüzünün tersine"), Back, FVector(0, -750, 0), 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRetreatJumps, "SoulsLike.Boss.RetreatHop.JumpsBackAndLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLRetreatJumps::RunTest(const FString& Parameters)
{
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	const ASLEnemyCharacter* Defaults = BossClass ? BossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
	if (!TestNotNull(TEXT("boss"), Defaults)) return false;
	TSubclassOf<UGameplayAbility> HopClass;
	for (const TSubclassOf<UGameplayAbility>& Ability : Defaults->GetStartupAbilities())
	{
		if (Ability && Ability->IsChildOf<USLRetreatHopAbility>()) HopClass = Ability;
	}
	if (!TestNotNull(TEXT("geri sekme"), HopClass.Get())) return false;
	const USLRetreatHopAbility* HopDefaults = HopClass->GetDefaultObject<USLRetreatHopAbility>();

	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	Boss->GetMesh()->InitAnim(true);
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	ASC->InitAbilityActorInfo(Boss, Boss);
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(HopClass));
	if (USLRetreatHopAbility* Instance = Cast<USLRetreatHopAbility>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance()))
	{
		Instance->SetStyleForTest(ESLRetreatStyle::Hop);   // bu test zıplamayı ölçer (deneme: boss şu an atılıyor)
	}
	if (!TestTrue(TEXT("sekme başladı"), ASC->TryActivateAbility(Handle))) return false;

	// Animasyon gövdeyi taşımaz (yerinde zıplatıyordu): yol fizikten gelir
	const UAnimInstance* Anim = Boss->GetMesh()->GetAnimInstance();
	TestTrue(TEXT("animasyon kökü yok sayılır"), Anim && Anim->RootMotionMode == ERootMotionMode::IgnoreRootMotion);

	// Animasyonun ayak kestiği an havalanır: hedef yok, yüzünün (+X) tersine
	World.Advance(0.3f);
	const UCharacterMovementComponent* Move = Boss->GetCharacterMovement();
	TestTrue(TEXT("havada"), Move->IsFalling());
	const FVector V = Move->Velocity;
	TestTrue(TEXT("yukarı sıçrar"), V.Z > 0.f);
	TestTrue(TEXT("geriye gider"), V.X < 0.f);
	TestEqual(TEXT("hava süresinde tam mesafe"), V.Size2D() * HopDefaults->GetHopAirTime(), static_cast<double>(HopDefaults->GetHopDistance()), 1.0);
	// Animasyonun havada kalan kısmı uçuşa yayılır: iniş pozu boss yere değince gelir
	TestTrue(TEXT("havadayken animasyon yavaş"), Anim && Anim->Montage_GetPlayRate(HopDefaults->GetHopMontage()) < 1.f);

	ASC->CancelAbilityHandle(Handle);
	TestTrue(TEXT("bitince kök hareketi geri"), Anim && Anim->RootMotionMode != ERootMotionMode::IgnoreRootMotion);
	return true;
}

namespace SLRetreatHopTestHelpers
{
	TSubclassOf<UGameplayAbility> FindBossHop(UClass*& OutBossClass)
	{
		OutBossClass = LoadClass<ASLEnemyCharacter>(nullptr,
			TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
		const ASLEnemyCharacter* Defaults = OutBossClass ? OutBossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
		if (!Defaults) return nullptr;
		for (const TSubclassOf<UGameplayAbility>& Ability : Defaults->GetStartupAbilities())
		{
			if (Ability && Ability->IsChildOf<USLRetreatHopAbility>()) return Ability;
		}
		return nullptr;
	}

	// Atılma yerde ölçülür: zemin olmadan boss düşer
	void SpawnFloor(UWorld* World)
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
		if (!Floor || !Cube) return;
		if (!Floor->HasActorBegunPlay()) Floor->DispatchBeginPlay();
		Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Floor->SetActorScale3D(FVector(60.f, 60.f, 1.f));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRetreatSnappy, "SoulsLike.Boss.RetreatHop.SnappyWithJuice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLRetreatSnappy::RunTest(const FString& Parameters)
{
	// Jump B ağır çekim gibi süzülmesin: kısa uçuş, inince hemen toparlanır; ses ve iz bıraksın
	UClass* BossClass = nullptr;
	const TSubclassOf<UGameplayAbility> HopClass = SLRetreatHopTestHelpers::FindBossHop(BossClass);
	if (!TestNotNull(TEXT("geri sekme"), HopClass.Get())) return false;
	const USLRetreatHopAbility* Hop = HopClass->GetDefaultObject<USLRetreatHopAbility>();
	TestTrue(*FString::Printf(TEXT("çevik uçuş (%.2f sn)"), Hop->GetHopAirTime()), Hop->GetHopAirTime() <= 0.55f);
	TestTrue(*FString::Printf(TEXT("inişten sonra kısa toparlanma (%.2f sn)"), Hop->GetLandRecovery()), Hop->GetLandRecovery() <= 0.3f);
	TestTrue(TEXT("kalkış sesi"), Hop->HasTakeoffSound());
	TestTrue(TEXT("iniş sesi"), Hop->HasLandSound());
	// Mavi hayalet izi oyuncu geri bildirimiyle beğenilmedi: sıçrayış sade
	TestEqual(TEXT("havada hayalet izi yok"), Hop->GetGhostCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRetreatEndsAfterLanding, "SoulsLike.Boss.RetreatHop.EndsSoonAfterLanding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLRetreatEndsAfterLanding::RunTest(const FString& Parameters)
{
	// İnişten sonra animasyonun kalanını beklemez: toparlanma bitince yetenek biter, boss hemen hamle yapar
	UClass* BossClass = nullptr;
	const TSubclassOf<UGameplayAbility> HopClass = SLRetreatHopTestHelpers::FindBossHop(BossClass);
	if (!TestNotNull(TEXT("geri sekme"), HopClass.Get())) return false;
	const USLRetreatHopAbility* HopDefaults = HopClass->GetDefaultObject<USLRetreatHopAbility>();

	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	Boss->GetMesh()->InitAnim(true);
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	ASC->InitAbilityActorInfo(Boss, Boss);
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(HopClass));
	if (USLRetreatHopAbility* Instance = Cast<USLRetreatHopAbility>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance()))
	{
		Instance->SetStyleForTest(ESLRetreatStyle::Hop);   // bu test zıplamayı ölçer (deneme: boss şu an atılıyor)
	}
	if (!TestTrue(TEXT("sekme başladı"), ASC->TryActivateAbility(Handle))) return false;

	const float Done = HopDefaults->GetAnimTakeoffTime() / HopDefaults->GetPlayRate() + HopDefaults->GetHopAirTime()
		+ HopDefaults->GetLandRecovery() + 0.1f;
	World.Advance(Done);
	const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle);
	TestTrue(*FString::Printf(TEXT("%.2f sn sonra bitti"), Done), Spec && !Spec->IsActive());

	int32 Ghosts = 0;
	for (TActorIterator<ASLGhostTrailActor> It(World.Get()); It; ++It) ++Ghosts;
	TestEqual(TEXT("uçuşta hayalet yok"), Ghosts, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRetreatDashes, "SoulsLike.Boss.RetreatHop.DashesBackLikePlayerShift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLRetreatDashes::RunTest(const FString& Parameters)
{
	// Deneme: Jump B yerine oyuncunun shift'i gibi yerde hızlı bir geri atılma (havalanmaz, hayalet izi bırakır)
	UClass* BossClass = nullptr;
	const TSubclassOf<UGameplayAbility> HopClass = SLRetreatHopTestHelpers::FindBossHop(BossClass);
	if (!TestNotNull(TEXT("geri sekme"), HopClass.Get())) return false;
	const USLRetreatHopAbility* Defaults = HopClass->GetDefaultObject<USLRetreatHopAbility>();
	TestTrue(TEXT("boss atılarak çekilir"), Defaults->GetStyle() == ESLRetreatStyle::Dash);
	TestNotNull(TEXT("geri atılma animasyonu"), Defaults->GetDashMontage());
	TestTrue(FString::Printf(TEXT("shift kadar hızlı (%.2f sn)"), Defaults->GetDashDuration()), Defaults->GetDashDuration() <= 0.4f);

	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SLRetreatHopTestHelpers::SpawnFloor(World.Get());
	ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 120), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	// Test dünyası aktörlere BeginPlay vermez: hareket tick'i kaydolsun
	if (!Boss->HasActorBegunPlay()) Boss->DispatchBeginPlay();
	if (!Boss->GetController()) Boss->SpawnDefaultController();
	if (USLEnemyBrainComponent* Brain = Boss->GetBrain()) Brain->SetComponentTickEnabled(false);
	Boss->GetMesh()->InitAnim(true);
	World.Advance(0.5f);   // yere otursun
	if (!TestTrue(TEXT("başta yerde"), Boss->GetCharacterMovement()->IsMovingOnGround())) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	ASC->InitAbilityActorInfo(Boss, Boss);
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(HopClass));
	const FVector Start = Boss->GetActorLocation();
	if (!TestTrue(TEXT("atılma başladı"), ASC->TryActivateAbility(Handle))) return false;

	// Hedef yok: yüzünün (+X) tersine; yerden kesilmez
	bool bLeftGround = false;
	const float Step = 1.f / 60.f;
	for (float T = 0.f; T < Defaults->GetDashDuration(); T += Step)
	{
		World.Advance(Step);
		bLeftGround |= Boss->GetCharacterMovement()->IsFalling();
	}
	const FVector Travel = Boss->GetActorLocation() - Start;
	TestFalse(TEXT("havalanmadı"), bLeftGround);
	TestTrue(FString::Printf(TEXT("geriye gitti (%s)"), *Travel.ToCompactString()), Travel.X < 0.f);
	TestTrue(FString::Printf(TEXT("tam mesafe (%.0f / %.0f)"), Travel.Size2D(), Defaults->GetHopDistance()),
		Travel.Size2D() >= Defaults->GetHopDistance() * 0.85f);

	int32 Ghosts = 0;
	for (TActorIterator<ASLGhostTrailActor> It(World.Get()); It; ++It) ++Ghosts;
	TestTrue(FString::Printf(TEXT("hayalet izi (%d)"), Ghosts), Ghosts > 0);

	World.Advance(Defaults->GetLandRecovery() + 0.1f);
	const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle);
	TestTrue(TEXT("toparlanınca bitti"), Spec && !Spec->IsActive());
	return true;
}

#endif
