// Uçan kılıçlar + havadan iniş (spec 2026-12-03 flying swords).

#include "Combat/SLFlyingSwordRules.h"
#include "Combat/SLFlyingSword.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystem.h"
#include "Components/PointLightComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Engine/StaticMesh.h"
#include "SLTestWorld.h"
#include "Abilities/SLFlyingSwordsAbility.h"
#include "Abilities/SLAirSlamAbility.h"
#include "AnimNotifyState_MotionWarping.h"
#include "Components/CapsuleComponent.h"
#include "RootMotionModifier.h"
#include "Combat/SLSlashProjectile.h"
#include "Abilities/SLParryCounterAbility.h"
#include "AI/SLEnemyBrainComponent.h"
#include "AI/SLMoveSet.h"
#include "SLGameplayTags.h"
#include "GameFramework/Character.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Characters/SLEnemyCharacter.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags FlyingSwordsTestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwordArc, "SoulsLike.Boss.FlyingSwords.ArcIsSymmetric", FlyingSwordsTestFlags)
bool FSLSwordArc::RunTest(const FString& Parameters)
{
	using namespace SLFlyingSwordRules;
	TestTrue(TEXT("ortadaki kılıç tam tepede"), ArcSlotOffset(2, 5, 60.f, 120.f).Equals(FVector(-30, 0, 180), 0.01f));
	const FVector First = ArcSlotOffset(0, 5, 60.f, 120.f);
	const FVector Last = ArcSlotOffset(4, 5, 60.f, 120.f);
	TestTrue(TEXT("uçlar yanlarda"), FMath::Abs(First.Y) > 1.f);
	TestEqual(TEXT("uçlar simetrik"), (float)First.Y, (float)-Last.Y, 0.01f);
	TestTrue(TEXT("tek kılıç tepede"), ArcSlotOffset(0, 1, 60.f, 120.f).Equals(FVector(-30, 0, 180), 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwordLaunchOrder, "SoulsLike.Boss.FlyingSwords.LaunchesInSequence", FlyingSwordsTestFlags)
bool FSLSwordLaunchOrder::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("ilki çağırma bitince"), SLFlyingSwordRules::LaunchDelay(0, 0.6f, 0.35f), 0.6f, 1e-4f);
	TestEqual(TEXT("beşincisi 1,4 sn sonra"), SLFlyingSwordRules::LaunchDelay(4, 0.6f, 0.35f), 2.0f, 1e-4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwordShatter, "SoulsLike.Boss.FlyingSwords.BlockShatters", FlyingSwordsTestFlags)
bool FSLSwordShatter::RunTest(const FString& Parameters)
{
	using namespace SLFlyingSwordRules;
	TestTrue(TEXT("blok kırar"), ShouldShatter(ESLHitResult::Blocked));
	TestTrue(TEXT("gard kırılması da kırar"), ShouldShatter(ESLHitResult::GuardBroken));
	TestTrue(TEXT("parry kırar"), ShouldShatter(ESLHitResult::Parried));
	TestFalse(TEXT("isabet hasar verir"), ShouldShatter(ESLHitResult::Hit));
	TestFalse(TEXT("yere düşürme hasar verir"), ShouldShatter(ESLHitResult::Knockdown));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwordPassThrough, "SoulsLike.Boss.FlyingSwords.PassThroughRules", FlyingSwordsTestFlags)
bool FSLSwordPassThrough::RunTest(const FString& Parameters)
{
	using namespace SLFlyingSwordRules;
	const AActor* Boss = GetDefault<AActor>();
	const AActor* Player = GetDefault<APawn>();
	TestTrue(TEXT("boş aktör"), ShouldPassThrough(nullptr, Boss, false, false));
	TestTrue(TEXT("çağıran boss'un kendisi"), ShouldPassThrough(Boss, Boss, false, false));
	TestTrue(TEXT("başka bir kılıç"), ShouldPassThrough(Player, Boss, true, false));
	TestTrue(TEXT("atılan oyuncu (dokunulmaz)"), ShouldPassThrough(Player, Boss, false, true));
	TestFalse(TEXT("duran oyuncu"), ShouldPassThrough(Player, Boss, false, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwordLaunch, "SoulsLike.Boss.FlyingSwords.LaunchSetsVelocity", FlyingSwordsTestFlags)
bool FSLSwordLaunch::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	ASLFlyingSword* Sword = World.Get()->SpawnActor<ASLFlyingSword>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("kılıç çıktı"), Sword)) return false;
	Sword->Init(nullptr, nullptr, FVector::ZeroVector, FVector(0, 0, 80), 10.f, nullptr);

	TestFalse(TEXT("fırlamadan önce bekliyor"), Sword->IsLaunched());
	TestTrue(TEXT("fırlamadan önce hareketsiz"), Sword->GetVelocity().IsNearlyZero());

	Sword->Launch(FVector(1000, 0, 0));
	TestTrue(TEXT("fırladı"), Sword->IsLaunched());
	TestEqual(TEXT("hedefe tam hızla"), (float)Sword->GetVelocity().X, Sword->Speed, 1.f);
	TestTrue(TEXT("ucu hedefe dönük"), Sword->GetActorForwardVector().Equals(FVector(1, 0, 0), 0.01f));
	return true;
}

namespace
{
	ASLEnemyCharacter* SpawnTestBoss(UWorld* World)
	{
		UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
			TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASLEnemyCharacter* Boss = BossClass ? World->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100),
			FRotator::ZeroRotator, Params) : nullptr;
		if (Boss) UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss)->InitAbilityActorInfo(Boss, Boss);
		return Boss;
	}

	int32 CountWaitingSwords(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<ASLFlyingSword> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->IsLaunched()) ++Count;
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwordsCancel, "SoulsLike.Boss.FlyingSwords.CancelledSummonLeavesNoSwords", FlyingSwordsTestFlags)
bool FSLSwordsCancel::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SpawnTestBoss(World.Get());
	if (!TestNotNull(TEXT("boss çıktı"), Boss)) return false;

	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLFlyingSwordsAbility::StaticClass()));
	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));
	World.Advance(0.3f);
	TestTrue(*FString::Printf(TEXT("kılıçlar çağrılıyor (%d)"), CountWaitingSwords(World.Get())),
		CountWaitingSwords(World.Get()) > 0);

	// Boss sendeledi / öldü: yetenek kesildi
	ASC->CancelAbilityHandle(Handle);
	World.Advance(0.05f);
	TestEqual(TEXT("bekleyen kılıç kalmadı"), CountWaitingSwords(World.Get()), 0);
	return true;
}

namespace
{
	// Test için yetenek örneğine tek adımlık bir montaj koyar (gerçek içerik Task 6'da)
	bool SetSingleTestStep(UObject* Ability, UAnimMontage* Montage)
	{
		FArrayProperty* Prop = Ability ? FindFProperty<FArrayProperty>(Ability->GetClass(), TEXT("Steps")) : nullptr;
		if (!Prop) return false;
		TArray<FSLAttackStep>& Steps = *Prop->ContainerPtrToValuePtr<TArray<FSLAttackStep>>(Ability);
		FSLAttackStep Step;
		Step.Montage = Montage;
		Steps = { Step };
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLAirSlamWalking, "SoulsLike.Boss.AirSlam.AirSlamRestoresWalking", FlyingSwordsTestFlags)
bool FSLAirSlamWalking::RunTest(const FString& Parameters)
{
	UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_RetreatHop.AM_Boss_RetreatHop"));
	if (!TestNotNull(TEXT("deneme montajı"), Montage)) return false;

	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SpawnTestBoss(World.Get());
	if (!TestNotNull(TEXT("boss çıktı"), Boss)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	UCharacterMovementComponent* Move = Boss->GetCharacterMovement();

	Boss->GetMesh()->InitAnim(true);   // montaj oynayabilsin
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLAirSlamAbility::StaticClass()));
	const FGameplayAbilitySpec* Given = ASC->FindAbilitySpecFromHandle(Handle);
	if (!TestTrue(TEXT("adım konuldu"), Given && SetSingleTestStep(Given->GetPrimaryInstance(), Montage))) return false;
	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));
	const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle);
	TestTrue(TEXT("yetenek sürüyor"), Spec && Spec->IsActive());
	TestEqual(TEXT("havadayken uçuşta"), (int32)Move->MovementMode.GetValue(), (int32)MOVE_Flying);
	// Dalışta oyuncunun kapsülüne takılıp üstüne çıkmasın
	const UCapsuleComponent* Capsule = Boss->GetCapsuleComponent();
	TestNotEqual(TEXT("havadayken oyuncuya takılmaz"),
		(int32)Capsule->GetCollisionResponseToChannel(ECC_Pawn), (int32)ECR_Block);

	// Parry / sendeleme: yetenek kesildi, boss yere döner
	ASC->CancelAbilityHandle(Handle);
	TestEqual(TEXT("kesilince yürüyüşe döner"), (int32)Move->MovementMode.GetValue(), (int32)MOVE_Walking);
	TestEqual(TEXT("bitince oyuncuyu yine iter"),
		(int32)Capsule->GetCollisionResponseToChannel(ECC_Pawn), (int32)ECR_Block);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLAirSlamWarpGround, "SoulsLike.Boss.AirSlam.DiveEndsOnGround", FlyingSwordsTestFlags)
bool FSLAirSlamWarpGround::RunTest(const FString& Parameters)
{
	UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_RetreatHop.AM_Boss_RetreatHop"));
	if (!TestNotNull(TEXT("deneme montajı"), Montage)) return false;

	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SpawnTestBoss(World.Get());
	if (!TestNotNull(TEXT("boss çıktı"), Boss)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	Boss->GetMesh()->InitAnim(true);

	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLAirSlamAbility::StaticClass()));
	const FGameplayAbilitySpec* Given = ASC->FindAbilitySpecFromHandle(Handle);
	if (!TestTrue(TEXT("adım konuldu"), Given && SetSingleTestStep(Given->GetPrimaryInstance(), Montage))) return false;
	const USLAirSlamAbility* Slam = Cast<USLAirSlamAbility>(Given->GetPrimaryInstance());

	const float GroundZ = Boss->GetActorLocation().Z;
	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));
	// Boss havadayken bile dalışın hedefi yer seviyesinde kalmalı
	Boss->SetActorLocation(Boss->GetActorLocation() + FVector(0.f, 0.f, 300.f));
	TestEqual(TEXT("dalış yere iner"), Slam->GetWarpHeight(), GroundZ, 1.f);
	ASC->CancelAbilityHandle(Handle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLAirSlamDiveFalls, "SoulsLike.Boss.AirSlam.DiveFallsToGround", FlyingSwordsTestFlags)
bool FSLAirSlamDiveFalls::RunTest(const FString& Parameters)
{
	// Gerçek iniş montajı: dalış, warp penceresinin başladığı an (1.78 sn) başlar
	UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_AirSlam.AM_Boss_AirSlam"));
	if (!TestNotNull(TEXT("iniş montajı"), Montage)) return false;

	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SpawnTestBoss(World.Get());
	if (!TestNotNull(TEXT("boss çıktı"), Boss)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	UCharacterMovementComponent* Move = Boss->GetCharacterMovement();
	Boss->GetMesh()->InitAnim(true);

	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLAirSlamAbility::StaticClass()));
	const FGameplayAbilitySpec* Given = ASC->FindAbilitySpecFromHandle(Handle);
	if (!TestTrue(TEXT("adım konuldu"), Given && SetSingleTestStep(Given->GetPrimaryInstance(), Montage))) return false;
	const ERootMotionMode::Type RootMotionBefore = Boss->GetMesh()->GetAnimInstance()->RootMotionMode;
	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));

	World.Advance(1.5f);
	TestEqual(TEXT("asılıyken uçuşta"), (int32)Move->MovementMode.GetValue(), (int32)MOVE_Flying);
	const USLAirSlamAbility* Slam = Cast<USLAirSlamAbility>(Given->GetPrimaryInstance());
	const float HangRate = Boss->GetMesh()->GetAnimInstance()->Montage_GetPlayRate(Montage);
	// Warp Z'yi güvenilir indirmiyor: dalışta yer çekimi indirir, warp yalnız yatayda yönlendirir
	World.Advance(0.4f);
	TestEqual(TEXT("dalışta düşüşe geçer"), (int32)Move->MovementMode.GetValue(), (int32)MOVE_Falling);
	// Dalışı yetenek sürer: animasyonun sıkışık ileri hareketi ve warp'ın dönüşü devre dışı
	const UAnimInstance* Anim = Boss->GetMesh()->GetAnimInstance();
	TestEqual(TEXT("dalışta kök hareket kapalı"), (int32)Anim->RootMotionMode.GetValue(), (int32)ERootMotionMode::IgnoreRootMotion);
	// Dalış hızlı: iniş animasyonu da aynı oranda hızlanır, iniş anı yere değişle denk kalır
	TestTrue(TEXT("dalış hızlandırılmış"), Slam && Slam->GetDiveSpeedUp() > 1.f);
	TestEqual(TEXT("dalışta animasyon hızlı"), Anim->Montage_GetPlayRate(Montage), HangRate * (Slam ? Slam->GetDiveSpeedUp() : 1.f), 0.01f);
	ASC->CancelAbilityHandle(Handle);
	TestEqual(TEXT("bitince kök hareket geri gelir"), (int32)Anim->RootMotionMode.GetValue(), (int32)RootMotionBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLAirSlamDiveArc, "SoulsLike.Boss.AirSlam.DiveArcLandsOnPoint", FlyingSwordsTestFlags)
bool FSLAirSlamDiveArc::RunTest(const FString& Parameters)
{
	// 1,25 m yukarıdan 10 m öteye 0,62 sn'de: yatay hız sabit, tam o noktaya iner
	const FVector From(0.f, 0.f, 125.f);
	const FVector Land(1000.f, 0.f, 0.f);
	constexpr float Time = 0.62f;
	constexpr float Gravity = 980.f;
	const FVector Velocity = USLAirSlamAbility::DiveVelocity(From, Land, Time, Gravity);
	const FVector Arrive = From + Velocity * Time + FVector(0.f, 0.f, -0.5f * Gravity * Time * Time);
	TestTrue(TEXT("noktaya iner"), Arrive.Equals(Land, 1.f));
	TestEqual(TEXT("yatay hız eşit dağılır"), (float)Velocity.Size2D(), 1000.f / Time, 1.f);

	// Oyuncunun kılıç menzili kadar önüne, yer seviyesine
	TestTrue(TEXT("önünde durur"), USLAirSlamAbility::DiveLandingPoint(From, FVector(1000.f, 0.f, 10.f), 110.f, 0.f)
		.Equals(FVector(890.f, 0.f, 0.f), 0.5f));
	// Zaten yakınsa olduğu yere iner (oyuncunun içine girmez)
	TestTrue(TEXT("yakınsa yerinde"), USLAirSlamAbility::DiveLandingPoint(From, FVector(50.f, 0.f, 0.f), 110.f, 0.f)
		.Equals(FVector(0.f, 0.f, 0.f), 0.5f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLParryCounterDefault, "SoulsLike.Boss.AirSlam.ParryCounterOffByDefault", FlyingSwordsTestFlags)
bool FSLParryCounterDefault::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("sıradan saldırı karşı saldırı vermez"), GetDefault<USLMeleeAttackAbility>()->GrantsParryCounter());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSlashIgnores, "SoulsLike.Player.ParryCounter.SlashIgnoresInstigatorAndExpires", FlyingSwordsTestFlags)
bool FSLSlashIgnores::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// A: kesiğin çıktığı yerde duran gövde (oyuncu), B: hedef (boss), çok uzakta
	ACharacter* A = World.Get()->SpawnActor<ACharacter>(ACharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	ACharacter* B = World.Get()->SpawnActor<ACharacter>(ACharacter::StaticClass(), FVector(100000, 0, 0), FRotator::ZeroRotator, Params);
	ASLSlashProjectile* Slash = World.Get()->SpawnActor<ASLSlashProjectile>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("aktörler"), A && B ? Slash : nullptr)) return false;

	Slash->Fire(nullptr, B, 50.f, nullptr);
	World.Advance(0.2f);
	TestTrue(TEXT("hedef dışı gövdeye çarpınca sönmez"), IsValid(Slash) && !Slash->IsActorBeingDestroyed());
	TestTrue(TEXT("hedefe doğru uçuyor"), IsValid(Slash) && Slash->GetVelocity().X > 1000.f);

	World.Advance(Slash->Lifetime + 0.2f);
	TestFalse(TEXT("ömrü bitince yok olur"), IsValid(Slash) && !Slash->IsActorBeingDestroyed());
	return true;
}

namespace
{
	template <typename T>
	const T* FindStartupAbility(const ASLCharacterBase* Character)
	{
		for (const TSubclassOf<UGameplayAbility>& Ability : Character->GetStartupAbilities())
		{
			if (Ability && Ability->IsChildOf<T>()) return Ability->GetDefaultObject<T>();
		}
		return nullptr;
	}

	// İlk sıradan hafif / ağır saldırının ilk adım hasarı (uçan kılıç ve kesik hasarı buna göre ölçeklenir)
	float FirstStepDamage(const ASLCharacterBase* Character, ESLAttackType Type)
	{
		for (const TSubclassOf<UGameplayAbility>& Ability : Character->GetStartupAbilities())
		{
			if (!Ability || Ability->IsChildOf<USLFlyingSwordsAbility>() || Ability->IsChildOf<USLAirSlamAbility>()) continue;
			const USLMeleeAttackAbility* Melee = Cast<USLMeleeAttackAbility>(Ability->GetDefaultObject());
			if (Melee && Melee->AttackType == Type && !Melee->GetSteps().IsEmpty()) return Melee->GetSteps()[0].Damage;
		}
		return -1.f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFlyingSwordsContent, "SoulsLike.Boss.Content.FlyingSwordsStringReady", FlyingSwordsTestFlags)
bool FSLFlyingSwordsContent::RunTest(const FString& Parameters)
{
	const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	const ASLEnemyCharacter* Boss = BossClass ? BossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
	if (!TestNotNull(TEXT("boss"), Boss)) return false;

	const USLFlyingSwordsAbility* Swords = FindStartupAbility<USLFlyingSwordsAbility>(Boss);
	const USLAirSlamAbility* Slam = FindStartupAbility<USLAirSlamAbility>(Boss);
	if (!TestNotNull(TEXT("boss'ta uçan kılıçlar"), Swords) || !TestNotNull(TEXT("boss'ta havadan iniş"), Slam)) return false;

	TestTrue(TEXT("iniş savuşturulunca karşı saldırı verir"), Slam->GrantsParryCounter());
	TestTrue(TEXT("iniş hafif saldırı (parry'lenebilir)"), Slam->AttackType == ESLAttackType::Light);
	const UAnimMontage* SlamMontage = Slam->GetSteps().IsEmpty() ? nullptr : Slam->GetSteps()[0].Montage.Get();
	TestTrue(TEXT("iniş montajı kök hareketli"), SlamMontage && SlamMontage->HasRootMotion());
	// Dizinin menzili 1500: oyuncu nerede olursa olsun iniş onun üstüne yönelmeli
	TestTrue(TEXT("iniş uzaktaki oyuncuya da yönelir"), Slam->GetMagnetRange() >= 3000.f);
	// "Z'yi yok say" açıkken Unreal dalışın inişini siler: boss hedefe havada varır
	bool bWarpUsesHeight = false;
	for (const FAnimNotifyEvent& Notify : SlamMontage ? SlamMontage->Notifies : TArray<FAnimNotifyEvent>())
	{
		const UAnimNotifyState_MotionWarping* Warp = Cast<UAnimNotifyState_MotionWarping>(Notify.NotifyStateClass);
		const URootMotionModifier_Warp* Modifier = Warp ? Cast<URootMotionModifier_Warp>(Warp->RootMotionModifier) : nullptr;
		if (Modifier) bWarpUsesHeight = !Modifier->bIgnoreZAxis;
	}
	TestTrue(TEXT("iniş warp'ı yüksekliği de kullanır"), bWarpUsesHeight);

	const float Light = FirstStepDamage(Boss, ESLAttackType::Light);
	TestTrue(*FString::Printf(TEXT("kılıç hasarı hafif vuruşun %%40'ı (%.1f / %.1f)"), Swords->GetSwordDamage(), Light),
		Light > 0.f && FMath::IsNearlyEqual(Swords->GetSwordDamage(), 0.4f * Light, 0.5f));

	// Kılıçlar büyük ve kırmızı ışıyan; alev topu değil, meteor gibi tepeden dalar; çarpma boss'un kırmızı efekti
	const ASLFlyingSword* SwordLook = Swords->GetSwordClass() ? Swords->GetSwordClass()->GetDefaultObject<ASLFlyingSword>() : nullptr;
	if (TestNotNull(TEXT("kılıç görünüşü (BP)"), SwordLook))
	{
		TestTrue(TEXT("kılıç büyük"), SwordLook->BladeScale >= 1.5f);
		TestNotNull(TEXT("parlama materyali"), SwordLook->GlowMaterial.Get());
		TestNull(TEXT("alev yok"), SwordLook->FlightEffect.Get());
		TestNull(TEXT("çarpma: boss temasının efekti"), SwordLook->ImpactEffect.Get());
		// Kullanıcı isteği: kavis yok, kılıç doğduğu yerden dümdüz oyuncuya gelir
		TestEqual(TEXT("düz uçuş (Meteor Height 0)"), SwordLook->MeteorHeight, 0.f);
	}

	const USLMoveSet* MoveSet = Boss->GetBrain() ? Boss->GetBrain()->GetMoveSet() : nullptr;
	if (!TestNotNull(TEXT("boss seri listesi"), MoveSet)) return false;
	const FSLAttackString* String = MoveSet->Strings.FindByPredicate(
		[](const FSLAttackString& S) { return S.Name == FName(TEXT("Ucan kiliclar")); });
	if (!TestNotNull(TEXT("\"Ucan kiliclar\" serisi"), String)) return false;
	TestTrue(TEXT("önce kılıçlar, sonra iniş"), String->Links.Num() == 2
		&& String->Links[0].Ability && String->Links[0].Ability->IsChildOf<USLFlyingSwordsAbility>()
		&& String->Links[1].Ability && String->Links[1].Ability->IsChildOf<USLAirSlamAbility>());
	TestEqual(TEXT("bekleme süresi"), String->Cooldown, 20.f, 0.01f);
	TestEqual(TEXT("yalnızca 2. fazda (fark belli olsun)"), (int32)String->PhaseMask, 0b10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLParryCounterContent, "SoulsLike.Player.Content.ParryCounterReady", FlyingSwordsTestFlags)
bool FSLParryCounterContent::RunTest(const FString& Parameters)
{
	const UClass* PlayerClass = LoadClass<ASLCharacterBase>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	const ASLCharacterBase* Player = PlayerClass ? PlayerClass->GetDefaultObject<ASLCharacterBase>() : nullptr;
	if (!TestNotNull(TEXT("oyuncu"), Player)) return false;

	const USLParryCounterAbility* Counter = FindStartupAbility<USLParryCounterAbility>(Player);
	if (!TestNotNull(TEXT("oyuncuda karşı saldırı"), Counter)) return false;
	TestTrue(TEXT("Event.ParryCounter ile tetiklenir"), Counter->IsTriggeredBy(SLGameplayTags::Event_ParryCounter));

	const float Heavy = FirstStepDamage(Player, ESLAttackType::Heavy);
	TestTrue(*FString::Printf(TEXT("kesik ağır vuruşun 1,5 katı (%.1f / %.1f)"), Counter->GetSlashDamage(), Heavy),
		Heavy > 0.f && FMath::IsNearlyEqual(Counter->GetSlashDamage(), 1.5f * Heavy, 0.5f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwordsInterrupted, "SoulsLike.Boss.FlyingSwords.InterruptedSummonEnds", FlyingSwordsTestFlags)
bool FSLSwordsInterrupted::RunTest(const FString& Parameters)
{
	UAnimMontage* Summon = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_SwordSummon.AM_Boss_SwordSummon"));
	UAnimMontage* Flinch = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_RetreatHop.AM_Boss_RetreatHop"));
	if (!TestNotNull(TEXT("montajlar"), Summon && Flinch ? Summon : nullptr)) return false;

	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SpawnTestBoss(World.Get());
	if (!TestNotNull(TEXT("boss çıktı"), Boss)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	Boss->GetMesh()->InitAnim(true);
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLFlyingSwordsAbility::StaticClass()));
	const FGameplayAbilitySpec* Given = ASC->FindAbilitySpecFromHandle(Handle);
	if (!TestTrue(TEXT("adım konuldu"), Given && SetSingleTestStep(Given->GetPrimaryInstance(), Summon))) return false;
	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));
	World.Advance(0.3f);

	// Darbe tepkisi çağırma duruşunu böler (yetenek iptal edilmeden)
	Boss->PlayAnimMontage(Flinch);
	World.Advance(0.05f);
	const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle);
	TestFalse(TEXT("bölünen çağırma biter"), Spec && Spec->IsActive());
	TestEqual(TEXT("bekleyen kılıç kalmadı"), CountWaitingSwords(World.Get()), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwordLook, "SoulsLike.Boss.FlyingSwords.BigGlowingSword", FlyingSwordsTestFlags)
bool FSLSwordLook::RunTest(const FString& Parameters)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
	UParticleSystem* Fire = LoadObject<UParticleSystem>(nullptr,
		TEXT("/Game/InfinityBladeEffects/Effects/FX_Mobile/Fire/combat/P_FireBall_Strong.P_FireBall_Strong"));
	if (!TestNotNull(TEXT("deneme varlıkları"), Mesh && Glow ? Fire : nullptr)) return false;

	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.bDeferConstruction = true;
	ASLFlyingSword* Sword = World.Get()->SpawnActor<ASLFlyingSword>(ASLFlyingSword::StaticClass(), FTransform::Identity, Params);
	if (!TestNotNull(TEXT("kılıç"), Sword)) return false;
	Sword->BladeScale = 2.5f;
	Sword->GlowMaterial = Glow;
	Sword->FlightEffect = Fire;
	Sword->FinishSpawning(FTransform::Identity);

	Sword->Init(nullptr, Mesh, FVector::ZeroVector, FVector(0, 100, 0), 10.f, nullptr);
	TestEqual(TEXT("kılıç büyük"), (float)Sword->GetBlade()->GetRelativeScale3D().X, 2.5f, 0.01f);
	TestTrue(TEXT("kılıç parlıyor (üst materyal)"), Sword->GetBlade()->GetOverlayMaterial() == Glow);
	TestTrue(TEXT("kırmızı ışık saçıyor"), Sword->GetGlowLight() && Sword->GetGlowLight()->IsVisible());
	TestNull(TEXT("beklerken ateş yok"), Sword->GetFlightFX());

	Sword->Launch(FVector(1000, 0, 0));
	// Efektler yalnızca görüntü üretebilen süreçte çıkar (testler -nullrhi ile koşar)
	if (FApp::CanEverRender())
	{
		TestTrue(TEXT("uçarken meteor ateşi"), Sword->GetFlightFX() && Sword->GetFlightFX()->IsActive());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwordArcForward, "SoulsLike.Boss.FlyingSwords.ArcForwardMovesSlots", FlyingSwordsTestFlags)
bool FSLSwordArcForward::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("ileri kaydırma"), (float)SLFlyingSwordRules::ArcSlotOffset(2, 5, 60.f, 120.f, 150.f).X, 150.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLMeteorPath, "SoulsLike.Boss.FlyingSwords.MeteorDivesFromAbove", FlyingSwordsTestFlags)
bool FSLMeteorPath::RunTest(const FString& Parameters)
{
	using namespace SLFlyingSwordRules;
	const FVector Start(0, 0, 300);
	const FVector Target(1000, 0, 0);
	const FVector Control = MeteorControlPoint(Start, Target, 600.f, 0.65f);
	TestEqual(TEXT("başta kılıcın yerinde"), BezierPoint(Start, Control, Target, 0.f), Start);
	TestEqual(TEXT("sonda hedefte"), BezierPoint(Start, Control, Target, 1.f), Target);
	TestTrue(TEXT("yolda iki uçtan da yükseğe çıkar"), BezierPoint(Start, Control, Target, 0.4f).Z > Start.Z);
	const FVector Dive = BezierTangent(Start, Control, Target, 1.f).GetSafeNormal();
	TestTrue(*FString::Printf(TEXT("hedefe dik iner (%.2f)"), Dive.Z), Dive.Z < -0.6f);
	TestTrue(TEXT("yükseklik 0: düz çizgi"), BezierPoint(Start, MeteorControlPoint(Start, Target, 0.f, 0.65f), Target, 0.5f)
		.Equals(FMath::Lerp(Start, Target, 0.5f), 1.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLMeteorFlight, "SoulsLike.Boss.FlyingSwords.MeteorReachesTarget", FlyingSwordsTestFlags)
bool FSLMeteorFlight::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.bDeferConstruction = true;
	ASLFlyingSword* Sword = World.Get()->SpawnActor<ASLFlyingSword>(ASLFlyingSword::StaticClass(),
		FTransform(FVector(0, 0, 300)), Params);
	if (!TestNotNull(TEXT("kılıç"), Sword)) return false;
	Sword->MeteorHeight = 600.f;
	Sword->FinishSpawning(FTransform(FVector(0, 0, 300)));
	Sword->Init(nullptr, nullptr, FVector::ZeroVector, FVector(0, 100, 0), 10.f, nullptr);

	Sword->Launch(FVector(1000, 0, 0));
	float MaxZ = 0.f;
	for (int32 i = 0; i < 20 && IsValid(Sword); ++i)
	{
		Sword->Tick(0.05f);   // test dünyası aktör tick'i çalıştırmıyor; kavisi doğrudan ilerlet
		MaxZ = FMath::Max(MaxZ, (float)Sword->GetActorLocation().Z);
	}
	TestTrue(*FString::Printf(TEXT("önce yükseldi (%.0f)"), MaxZ), MaxZ > 400.f);
	TestTrue(*FString::Printf(TEXT("hedefe ulaştı (%s)"), *Sword->GetActorLocation().ToString()),
		FVector::Dist(Sword->GetActorLocation(), FVector(1000, 0, 0)) < 250.f || Sword->GetActorLocation().Z < 0.f);
	TestTrue(TEXT("aşağı bakarak dalıyor"), Sword->GetActorForwardVector().Z < -0.3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLAirSlamDiveTime, "SoulsLike.Boss.AirSlam.DiveTimeShrinksWithSpeedUp", FlyingSwordsTestFlags)
bool FSLAirSlamDiveTime::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("hızlandırma yok"), USLAirSlamAbility::DiveTime(0.62f, 1.25f, 1.f), 0.62f / 1.25f, 1e-4f);
	TestEqual(TEXT("1,6 kat hızlı"), USLAirSlamAbility::DiveTime(0.62f, 1.25f, 1.6f), 0.62f / (1.25f * 1.6f), 1e-4f);
	TestTrue(TEXT("sıfır hıza bölmez"), USLAirSlamAbility::DiveTime(0.62f, 0.f, 0.f) > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwordsRiseEarly, "SoulsLike.Boss.FlyingSwords.RisesBeforeLastSword", FlyingSwordsTestFlags)
bool FSLSwordsRiseEarly::RunTest(const FString& Parameters)
{
	// 5 kılıç, 0,6 sn çağırma, 0,35 sn ara: son kılıç 2,0 sn'de; havadan iniş ondan 0,4 sn önce başlar
	TestEqual(TEXT("son kılıçtan önce biter"), SLFlyingSwordRules::FinishDelay(5, 0.6f, 0.35f, 0.4f), 1.6f, 1e-4f);
	TestEqual(TEXT("öncelik yoksa son kılıçta"), SLFlyingSwordRules::FinishDelay(5, 0.6f, 0.35f, 0.f), 2.0f, 1e-4f);
	TestEqual(TEXT("ilk kılıçtan önce bitmez"), SLFlyingSwordRules::FinishDelay(5, 0.6f, 0.35f, 5.f), 0.6f, 1e-4f);

	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SpawnTestBoss(World.Get());
	if (!TestNotNull(TEXT("boss çıktı"), Boss)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLFlyingSwordsAbility::StaticClass()));
	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));

	// Yetenek son kılıçtan önce biter (sıradaki halka, havadan iniş, kalkmaya başlar) ama kalan kılıçlar havada bekler
	World.Advance(1.7f);
	const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle);
	TestFalse(TEXT("yetenek bitti"), Spec && Spec->IsActive());
	TestTrue(*FString::Printf(TEXT("son kılıç havada bekliyor (%d)"), CountWaitingSwords(World.Get())),
		CountWaitingSwords(World.Get()) > 0);

	// ...ve zamanı gelince yine fırlar (silinmez)
	World.Advance(0.5f);
	TestEqual(TEXT("bekleyen kılıç kalmadı"), CountWaitingSwords(World.Get()), 0);
	int32 Flying = 0;
	for (TActorIterator<ASLFlyingSword> It(World.Get()); It; ++It)
	{
		if (IsValid(*It) && It->IsLaunched()) ++Flying;
	}
	TestTrue(*FString::Printf(TEXT("son kılıç fırladı (%d)"), Flying), Flying > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLAirSlamDiveHoms, "SoulsLike.Boss.AirSlam.DiveHomesOnPlayer", FlyingSwordsTestFlags)
bool FSLAirSlamDiveHoms::RunTest(const FString& Parameters)
{
	// Boss tepeden inerken oyuncu kaçarsa dalış onun yeni yerine kıvrılır; son anda kaçan ise kurtulur
	constexpr float Gravity = 980.f, Dive = 0.5f, Cutoff = 0.12f, Step = 1.f / 60.f;
	auto Simulate = [&](float MoveAt, const FVector& Moved) -> FVector
	{
		FVector Pos(0.f, 0.f, 400.f);
		FVector Land(300.f, 0.f, 0.f);
		FVector Vel = USLAirSlamAbility::DiveVelocity(Pos, Land, Dive, Gravity);
		for (float T = 0.f; T < Dive - KINDA_SMALL_NUMBER; T += Step)
		{
			if (T >= MoveAt) Land = Moved;
			Vel = USLAirSlamAbility::DiveSteerVelocity(Pos, Land, Dive - T, Gravity, Cutoff, Vel);
			Pos += Vel * Step + FVector(0.f, 0.f, -0.5f * Gravity * Step * Step);
			Vel.Z -= Gravity * Step;
		}
		return Pos;
	};
	const FVector Moved(300.f, 250.f, 0.f);
	const FVector Early = Simulate(0.2f, Moved);
	AddInfo(FString::Printf(TEXT("erken kaçış iniş %s"), *Early.ToCompactString()));
	TestTrue(TEXT("dalış oyuncunun yeni yerine iner"), FVector::Dist2D(Early, Moved) < 30.f);
	TestTrue(TEXT("yere iner"), FMath::Abs(Early.Z) < 30.f);
	const FVector Late = Simulate(Dive - 0.06f, Moved);
	TestTrue(TEXT("son anda kaçan kurtulur"), FVector::Dist2D(Late, Moved) > 200.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFlyingSwordsRetreatDashes, "SoulsLike.Boss.FlyingSwords.RetreatIsDashNotJump", FlyingSwordsTestFlags)
bool FSLFlyingSwordsRetreatDashes::RunTest(const FString& Parameters)
{
	// Oyuncu yakınken kılıçlardan önce geri çekilme: Jump B değil, bossun shift atılması (yerde, hızlı)
	UClass* AbilityClass = LoadClass<USLFlyingSwordsAbility>(nullptr, TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_FlyingSwords.GA_Boss_FlyingSwords_C"));
	if (!TestNotNull(TEXT("GA_Boss_FlyingSwords"), AbilityClass)) return false;
	const USLFlyingSwordsAbility* CDO = AbilityClass->GetDefaultObject<USLFlyingSwordsAbility>();
	const UAnimMontage* Retreat = CDO->GetRetreatMontage();
	if (!TestNotNull(TEXT("geri çekilme montajı"), Retreat)) return false;
	for (const FSlotAnimationTrack& Track : Retreat->SlotAnimTracks)
	{
		for (const FAnimSegment& Segment : Track.AnimTrack.AnimSegments)
		{
			const FString Anim = GetNameSafe(Segment.GetAnimReference());
			TestFalse(*FString::Printf(TEXT("zıplama animasyonu yok (%s)"), *Anim), Anim.Contains(TEXT("Jump")));
		}
	}
	TestTrue(TEXT("atılma montajı"), Retreat->GetName().Contains(TEXT("Dash")));
	TestTrue(TEXT("yerde geri atılır"), CDO->GetRetreatDashDistance() > 0.f);
	return true;
}

#endif
