// İdman: boss her saldırısını yerinde duran oyuncuya yapar; her kılıç penceresi hasar vermeli.
// Yapı testleri (warp süresi, iz genişliği) geçse de vuruşun gerçekten değip değmediğini yalnızca bu gösterir.

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLAttributeSet.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "AI/SLAIController.h"
#include "AI/SLEnemyBrainComponent.h"
#include "AI/SLMoveSet.h"
#include "Animation/AnimMontage.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "BrainComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "Combat/SLCombatComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "AnimNotifyState_MotionWarping.h"
#include "RootMotionModifier.h"
#include "SLTestWorld.h"
#include "SoulsLike.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLSparringTestHelpers
{
	constexpr EAutomationTestFlags SparringTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const TCHAR* SparringBossPath = TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C");
	const TCHAR* SparringPlayerPath = TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C");
	constexpr float SparringStep = 1.f / 60.f;
	constexpr float SparringTimeout = 12.f;
	constexpr float SparringSpawnZ = 100.f;

	int32 CountTraceWindows(const TArray<FSLAttackStep>& Steps)
	{
		int32 Count = 0;
		for (const FSLAttackStep& Step : Steps)
		{
			if (!Step.Montage) continue;
			for (const FAnimNotifyEvent& Notify : Step.Montage->Notifies)
			{
				if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>()) ++Count;
			}
		}
		return Count;
	}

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

	struct FSparringResult
	{
		int32 Traces = 0;
		int32 Hits = 0;
		bool bStarted = false;
		float Travelled = 0.f;
		FString PerMontage;
		FString Diagnostics;
	};

	// Oyuncu orijinde +X'e bakar, boss Distance önde ona bakar; boss yalnızca bu saldırıyı yapar
	FSparringResult RunSparring(UClass* AbilityClass, int32 Chain, float Distance, float BossYawOffset = 0.f)
	{
		FSparringResult Result;
		FSLTestWorld World;
		SpawnFloor(World.Get());
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, SparringPlayerPath);
		UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, SparringBossPath);
		ASLPlayerCharacter* Player = World.Get()->SpawnActor<ASLPlayerCharacter>(PlayerClass, FVector(0, 0, SparringSpawnZ), FRotator::ZeroRotator, Params);
		ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(Distance, 0, SparringSpawnZ), FRotator(0, 180, 0), Params);
		if (!Player || !Boss) return Result;

		UAbilitySystemComponent* PlayerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player);
		UAbilitySystemComponent* BossASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
		// Test dünyası aktörlere BeginPlay vermez: tick'leri (animasyon, hareket) kaydolsun
		for (AActor* Actor : { static_cast<AActor*>(Player), static_cast<AActor*>(Boss) })
		{
			if (!Actor->HasActorBegunPlay()) Actor->DispatchBeginPlay();
		}
		PlayerASC->InitAbilityActorInfo(Player, Player);
		BossASC->InitAbilityActorInfo(Boss, Boss);
		for (ACharacter* Character : { static_cast<ACharacter*>(Player), static_cast<ACharacter*>(Boss) })
		{
			Character->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Character->GetMesh()->InitAnim(true);
		}
		PlayerASC->SetNumericAttributeBase(USLAttributeSet::GetMaxHealthAttribute(), 100000.f);
		PlayerASC->SetNumericAttributeBase(USLAttributeSet::GetHealthAttribute(), 100000.f);
		for (const FGameplayAttribute& Attribute : { USLAttributeSet::GetMaxStaminaAttribute(), USLAttributeSet::GetStaminaAttribute(),
			USLAttributeSet::GetMaxFocusAttribute(), USLAttributeSet::GetFocusAttribute() })
		{
			BossASC->SetNumericAttributeBase(Attribute, 10000.f);
		}

		// Beyin karışmasın: yalnızca hedefi tutsun
		if (!Boss->GetController()) Boss->SpawnDefaultController();
		ASLAIController* AI = Cast<ASLAIController>(Boss->GetController());
		if (AI)
		{
			if (UBrainComponent* Logic = AI->GetBrainComponent()) Logic->StopLogic(TEXT("Sparring"));
			AI->TargetActor = Player;
			AI->SetFocus(Player);   // oyundaki gibi kontrol yönü hedefe baksın
		}
		if (USLEnemyBrainComponent* Brain = Boss->GetBrain()) Brain->SetComponentTickEnabled(false);
		World.Advance(0.2f, SparringStep);   // yere otursunlar
		// Oyuncu bossun yanında/arkasında yakalanırsa (etrafından dolanınca): boss o yöne bakmıyor
		if (BossYawOffset != 0.f) Boss->SetActorRotation(FRotator(0.f, 180.f + BossYawOffset, 0.f));

		const FGameplayAbilitySpecHandle Handle = BossASC->GiveAbility(FGameplayAbilitySpec(AbilityClass));
		FGameplayAbilitySpec* Spec = BossASC->FindAbilitySpecFromHandle(Handle);
		USLMeleeAttackAbility* Instance = Spec ? Cast<USLMeleeAttackAbility>(Spec->GetPrimaryInstance()) : nullptr;
		const USLMeleeAttackAbility* CDO = AbilityClass->GetDefaultObject<USLMeleeAttackAbility>();
		if (Instance) Instance->ForceNextChain(Chain);
		Result.Traces = CountTraceWindows(CDO->GetChainSteps(Chain));
		Result.bStarted = BossASC->TryActivateAbility(Handle);
		if (!Result.bStarted) return Result;

		TMap<FString, int32> HitsByMontage;
		TSet<FString> MontagesSeen;
		const FVector BossStart = Boss->GetActorLocation();
		float ActiveTime = 0.f;
		float LastHealth = Player->GetHealth();
		for (float T = 0.f; T < SparringTimeout; T += SparringStep)
		{
			Spec = BossASC->FindAbilitySpecFromHandle(Handle);
			if (!Spec || !Spec->IsActive()) break;
			FGameplayEventData Input;   // yapay zekânın kombo isteği: her adım devam etsin
			BossASC->HandleGameplayEvent(CDO->GetComboInputTag(), &Input);
			World.Advance(SparringStep, SparringStep);
			ActiveTime += SparringStep;
			MontagesSeen.Add(GetNameSafe(Boss->GetCurrentMontage()));
			const float Health = Player->GetHealth();
			if (Health < LastHealth - KINDA_SMALL_NUMBER)
			{
				++Result.Hits;
				HitsByMontage.FindOrAdd(GetNameSafe(Boss->GetCurrentMontage()))++;
			}
			LastHealth = Health;
		}
		Result.Travelled = FVector::Dist2D(BossStart, Boss->GetActorLocation());
		for (const TPair<FString, int32>& Pair : HitsByMontage) Result.PerMontage += FString::Printf(TEXT(" %s=%d"), *Pair.Key, Pair.Value);
		Result.Diagnostics = FString::Printf(TEXT("aktif %.2fs, boss %.0f cm ilerledi, oyuncuya %.0f cm, montajlar [%s], animinst %s"),
			ActiveTime, FVector::Dist2D(BossStart, Boss->GetActorLocation()),
			FVector::Dist2D(Player->GetActorLocation(), Boss->GetActorLocation()),
			*FString::Join(MontagesSeen.Array(), TEXT(",")), *GetNameSafe(Boss->GetMesh()->GetAnimInstance()));
		{
			USkeletalMeshComponent* Mesh = Boss->GetMesh();
			UAnimInstance* Anim = Mesh->GetAnimInstance();
			Result.Diagnostics += FString::Printf(TEXT(" | pos %.2f, tickreg %d enabled %d, worldtime %.2f, shouldTickPose %d, hasbegun %d, actortick %d"),
				Anim && Anim->GetCurrentActiveMontage() ? Anim->Montage_GetPosition(Anim->GetCurrentActiveMontage()) : -1.f,
				Mesh->PrimaryComponentTick.IsTickFunctionRegistered(), Mesh->IsComponentTickEnabled(),
				World.Get()->GetTimeSeconds(), Mesh->ShouldTickPose(), Boss->HasActorBegunPlay(),
				Boss->PrimaryActorTick.IsTickFunctionRegistered());
		}
		return Result;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossSparringEverySwingLands, "SoulsLike.Boss.Sparring.EverySwingLandsOnStandingPlayer",
	SLSparringTestHelpers::SparringTestFlags)
bool FSLBossSparringEverySwingLands::RunTest(const FString& Parameters)
{
	using namespace SLSparringTestHelpers;
	IConsoleVariable* TraceDebug = IConsoleManager::Get().FindConsoleVariable(TEXT("sl.DebugWeaponTrace"));
	if (TraceDebug) TraceDebug->Set(1);

	for (const TCHAR* Name : { TEXT("GA_Boss_Light"), TEXT("GA_Boss_Heavy"), TEXT("GA_Boss_Flurry"), TEXT("GA_Boss_Iai"),
		TEXT("GA_Boss_Skill6"), TEXT("GA_Boss_Skill9"), TEXT("GA_Boss_Skill11"), TEXT("GA_Boss_LeapSlash") })
	{
		const FString Path = FString::Printf(TEXT("/Game/SoulsLike/Enemies/EnemyAbility/%s.%s_C"), Name, Name);
		UClass* AbilityClass = LoadClass<USLMeleeAttackAbility>(nullptr, *Path);
		if (!TestNotNull(Name, AbilityClass)) continue;
		const int32 Chains = AbilityClass->GetDefaultObject<USLMeleeAttackAbility>()->GetChainCountForTest();
		for (int32 Chain = 0; Chain < Chains; ++Chain)
		{
			for (const float Distance : { 220.f, 400.f })
			{
				UE_LOG(LogSoulsLike, Display, TEXT("[Sparring] === %s zincir %d mesafe %.0f"), Name, Chain, Distance);
				const FSparringResult Result = RunSparring(AbilityClass, Chain, Distance);
				const FString Line = FString::Printf(TEXT("%s zincir %d mesafe %.0f: %d/%d vuruş değdi (%s)"),
					Name, Chain, Distance, Result.Hits, Result.Traces, *Result.PerMontage);
				UE_LOG(LogSoulsLike, Display, TEXT("[Sparring] %s | %s"), *Line, *Result.Diagnostics);
				if (!TestTrue(FString::Printf(TEXT("%s zincir %d başladı"), Name, Chain), Result.bStarted)) continue;
				TestEqual(Line, Result.Hits, Result.Traces);
			}
		}
	}
	if (TraceDebug) TraceDebug->Set(0);
	return true;
}

#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace SLSparringCalibrationHelpers
{
	using namespace SLSparringTestHelpers;

	// Warp olmadan: oyuncu Distance öndeyken montajın kılıç pencerelerinden kaçı değer
	int32 CountRawHits(UWorld* World, ASLEnemyCharacter* Boss, ACharacter* Player, UAnimMontage* Montage, float Rate, float Distance)
	{
		Boss->StopAnimMontage();
		Boss->GetCharacterMovement()->StopMovementImmediately();
		Player->GetCharacterMovement()->StopMovementImmediately();
		Player->SetActorLocation(FVector(0, 0, SparringSpawnZ), false, nullptr, ETeleportType::TeleportPhysics);
		Boss->SetActorLocationAndRotation(FVector(Distance, 0, SparringSpawnZ), FRotator(0, 180, 0), false, nullptr, ETeleportType::TeleportPhysics);
		for (float T = 0.f; T < 0.1f; T += SparringStep)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, SparringStep);
		}

		USLCombatComponent* Combat = Boss->FindComponentByClass<USLCombatComponent>();
		int32 Hits = 0;
		const FDelegateHandle Handle = Combat->OnWeaponHit.AddLambda([&Hits, Player](AActor* Target, const FHitResult&)
		{
			if (Target == Player) ++Hits;
		});
		const float Length = Boss->PlayAnimMontage(Montage, Rate);
		for (float T = 0.f; T < Length + 0.1f; T += SparringStep)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, SparringStep);
		}
		Combat->OnWeaponHit.Remove(Handle);
		Boss->StopAnimMontage();
		return Hits;
	}
}


#endif


#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSwingSweepsOver, "SoulsLike.Combat.Trace.SwingArcCoversTargetInside",
	SLSparringTestHelpers::SparringTestFlags)
bool FSLSwingSweepsOver::RunTest(const FString& Parameters)
{
	const FVector2D Pivot(0.f, 0.f);
	constexpr float Radius = 34.f;
	// Yatay kesik: kılıç ucu sağdan sola geçer, hedef boss ile uç arasında (kol ve kabza ona değer)
	TestTrue(TEXT("yayın içinde"), USLCombatComponent::SwingSweepsOver(Pivot, FVector2D(100, -100), FVector2D(100, 100), FVector2D(60, 0), Radius));
	TestFalse(TEXT("kılıç ucunun ötesinde"), USLCombatComponent::SwingSweepsOver(Pivot, FVector2D(100, -100), FVector2D(100, 100), FVector2D(250, 0), Radius));
	TestFalse(TEXT("bossun arkasında"), USLCombatComponent::SwingSweepsOver(Pivot, FVector2D(100, -100), FVector2D(100, 100), FVector2D(-100, 0), Radius));
	TestFalse(TEXT("kesik daha yana ulaşmadı"), USLCombatComponent::SwingSweepsOver(Pivot, FVector2D(100, -100), FVector2D(141, 0), FVector2D(60, 120), Radius));
	// Dürtme: uç ileri gider, hedef çizgiye yakınsa değer
	TestTrue(TEXT("dürtme çizgisine yakın"), USLCombatComponent::SwingSweepsOver(Pivot, FVector2D(50, 0), FVector2D(150, 0), FVector2D(120, 30), Radius));
	TestFalse(TEXT("dürtmenin yanında uzak"), USLCombatComponent::SwingSweepsOver(Pivot, FVector2D(50, 0), FVector2D(150, 0), FVector2D(120, 80), Radius));
	// Yükseklik: kılıç gövdenin boyu içinde mi
	TestTrue(TEXT("göğüs hizası"), USLCombatComponent::HeightOverlaps(120.f, 140.f, 100.f, 90.f));
	TestFalse(TEXT("başın üstünden"), USLCombatComponent::HeightOverlaps(260.f, 280.f, 100.f, 90.f));
	return true;
}

#endif

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLWarpAimsAtHitMoment, "SoulsLike.Combat.Warp.AimsAtHitMoment",
	SLSparringTestHelpers::SparringTestFlags)
bool FSLWarpAimsAtHitMoment::RunTest(const FString& Parameters)
{
	// Warp bitince animasyon 100 cm ilerleyip 90 derece sola dönüyorsa: warp onu o kadar geride ve
	// o kadar sağa dönük bırakır ki vuruş anında hedefin önünde ve ona dönük olsun
	FVector Location(300.f, 0.f, 0.f);
	FVector Facing(1.f, 0.f, 0.f);
	USLMeleeAttackAbility::CompensatePostWarp(Location, Facing, FVector(100.f, 0.f, 0.f), 90.f);
	TestTrue(TEXT("yüz 90 derece geride"), Facing.Equals(FVector(0.f, -1.f, 0.f), 0.01f));
	TestTrue(TEXT("konum ilerlemeyi karşılar"), Location.Equals(FVector(300.f, 100.f, 0.f), 0.5f));

	// Hareket yoksa değişmez
	FVector Same(50.f, 20.f, 0.f), SameFacing(0.f, 1.f, 0.f);
	USLMeleeAttackAbility::CompensatePostWarp(Same, SameFacing, FVector::ZeroVector, 0.f);
	TestTrue(TEXT("hareketsiz"), Same.Equals(FVector(50.f, 20.f, 0.f)) && SameFacing.Equals(FVector(0.f, 1.f, 0.f)));

	// Montajdan: C_1 warp 0-0.43, kesik 0.43'te başlar
	const UAnimMontage* C1 = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Animations/OneHand/AM_1H_C_1.AM_1H_C_1"));
	float WarpEnd = 0.f, HitTime = 0.f;
	if (TestNotNull(TEXT("AM_1H_C_1"), C1) &&
		TestTrue(TEXT("C_1 vuruşu bulunur"), USLMeleeAttackAbility::FindNextHitTiming(C1, 0.f, WarpEnd, HitTime)))
	{
		TestEqual(TEXT("warp sonu"), WarpEnd, 0.43f, 0.02f);
		TestTrue(TEXT("vuruş anı kesiğin içinde"), HitTime > 0.43f && HitTime < 0.63f);
	}
	// Flurry: tek uzun warp üç kesiği kapsar; ilk kesik için warp vuruş anında biter sayılır
	const UAnimMontage* Flurry = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Animations/OneHand/AM_1H_Skill_Flurry.AM_1H_Skill_Flurry"));
	if (TestNotNull(TEXT("Flurry"), Flurry) &&
		TestTrue(TEXT("Flurry ikinci kesik"), USLMeleeAttackAbility::FindNextHitTiming(Flurry, 0.9f, WarpEnd, HitTime)))
	{
		TestTrue(TEXT("ikinci kesik 1.09'dan sonra"), HitTime > 1.09f && HitTime < 1.43f);
		TestTrue(TEXT("warp vuruştan sonra bitmez"), WarpEnd <= HitTime + KINDA_SMALL_NUMBER);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossTracksPlayerOnTheSide, "SoulsLike.Boss.Sparring.TracksPlayerOnTheSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSLBossTracksPlayerOnTheSide::RunTest(const FString& Parameters)
{
	using namespace SLSparringTestHelpers;
	// Oyuncu shift'le bossun yanına geçti: yeni hamle yine oyuncuya dönüp gelmeli (90° dışında hedef kaybolmasın)
	for (const TCHAR* Name : { TEXT("GA_Boss_Light"), TEXT("GA_Boss_Heavy"), TEXT("GA_Boss_Skill9") })
	{
		const FString Path = FString::Printf(TEXT("/Game/SoulsLike/Enemies/EnemyAbility/%s.%s_C"), Name, Name);
		UClass* AbilityClass = LoadClass<USLMeleeAttackAbility>(nullptr, *Path);
		if (!TestNotNull(Name, AbilityClass)) continue;
		const FSparringResult Result = RunSparring(AbilityClass, 0, 250.f, /*BossYawOffset*/ 110.f);
		AddInfo(FString::Printf(TEXT("%s yandan: %d/%d | %s"), Name, Result.Hits, Result.Traces, *Result.Diagnostics.Left(120)));
		TestTrue(*FString::Printf(TEXT("%s başladı"), Name), Result.bStarted);
		TestTrue(*FString::Printf(TEXT("%s ilk kesik bile değer (%d/%d)"), Name, Result.Hits, Result.Traces), Result.Hits >= Result.Traces && Result.Traces > 0);
	}
	return true;
}

#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossWarpEndsBeforeEachSwing, "SoulsLike.Boss.Content.WarpEndsBeforeEachSwing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSLBossWarpEndsBeforeEachSwing::RunTest(const FString& Parameters)
{
	// Boss yaklaşmasını tüm bir kesişin üstüne yaymamalı: aksi halde ilk kesişte daha yoldadır ve kılıç boşa iner.
	// Ayrıca warp "Facing" dönüşü kullanmamalı: boss warp noktasını geçince 180° arkasını döner.
	constexpr float Slack = 0.02f;
	for (const TCHAR* Name : { TEXT("GA_Boss_Light"), TEXT("GA_Boss_Heavy"), TEXT("GA_Boss_Flurry"), TEXT("GA_Boss_Iai"),
		TEXT("GA_Boss_Skill6"), TEXT("GA_Boss_Skill9"), TEXT("GA_Boss_Skill11"), TEXT("GA_Boss_LeapSlash") })
	{
		const FString Path = FString::Printf(TEXT("/Game/SoulsLike/Enemies/EnemyAbility/%s.%s_C"), Name, Name);
		UClass* AbilityClass = LoadClass<USLMeleeAttackAbility>(nullptr, *Path);
		if (!TestNotNull(Name, AbilityClass)) continue;
		const USLMeleeAttackAbility* CDO = AbilityClass->GetDefaultObject<USLMeleeAttackAbility>();
		for (int32 Chain = 0; Chain < CDO->GetChainCountForTest(); ++Chain)
		{
			for (const FSLAttackStep& Step : CDO->GetChainSteps(Chain))
			{
				const UAnimMontage* Montage = Step.Montage;
				if (!Montage) continue;
				// İstisna: LeapSlash'in ilk kesişi havada, sıçrayışın ortasında; iniş ikinci kesiştir (oyuncuyla ortak montaj)
				const bool bLeapInAir = Montage->GetName() == TEXT("AM_LeapSlash");
				for (const FAnimNotifyEvent& Warp : Montage->Notifies)
				{
					const UAnimNotifyState_MotionWarping* State = Cast<UAnimNotifyState_MotionWarping>(Warp.NotifyStateClass);
					const URootMotionModifier_Warp* Modifier = State ? Cast<URootMotionModifier_Warp>(State->RootMotionModifier) : nullptr;
					if (!Modifier) continue;
					TestTrue(FString::Printf(TEXT("%s warp dönüşü Default"), *Montage->GetName()),
						Modifier->RotationType == EMotionWarpRotationType::Default);
					if (!Modifier->bWarpTranslation || bLeapInAir) continue;
					const float WarpStart = Warp.GetTriggerTime();
					const float WarpEnd = WarpStart + Warp.GetDuration();
					for (const FAnimNotifyEvent& Trace : Montage->Notifies)
					{
						if (!Trace.NotifyStateClass || !Trace.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>()) continue;
						const float SwingStart = Trace.GetTriggerTime();
						const float SwingEnd = SwingStart + Trace.GetDuration();
						TestFalse(FString::Printf(TEXT("%s warp %.2f-%.2f kesişi %.2f-%.2f tümüyle kapsıyor"), *Montage->GetName(), WarpStart, WarpEnd, SwingStart, SwingEnd),
							WarpStart + Slack < SwingStart && SwingEnd + Slack < WarpEnd);
					}
				}
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossSkill11LungesFromAfar, "SoulsLike.Boss.Sparring.Skill11LungesFromAfar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSLBossSkill11LungesFromAfar::RunTest(const FString& Parameters)
{
	using namespace SLSparringTestHelpers;
	// Kırmızı saplama uzun bir atılma: 6.5 m uzaktaki oyuncuya kadar gelip değmeli
	constexpr float Distance = 650.f;
	UClass* AbilityClass = LoadClass<USLMeleeAttackAbility>(nullptr, TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Skill11.GA_Boss_Skill11_C"));
	if (!TestNotNull(TEXT("GA_Boss_Skill11"), AbilityClass)) return false;
	const FSparringResult Result = RunSparring(AbilityClass, 0, Distance);
	AddInfo(FString::Printf(TEXT("Skill11 %.0f cm: %d/%d, %.0f cm ilerledi | %s"), Distance, Result.Hits, Result.Traces, Result.Travelled, *Result.Diagnostics));
	TestTrue(TEXT("saplama başladı"), Result.bStarted);
	TestEqual(TEXT("saplama uzaktan değer"), Result.Hits, Result.Traces);
	TestTrue(TEXT("boss oyuncuya kadar atıldı"), Result.Travelled > Distance - 250.f);

	// Yapay zekâ tek başına saplamayı uzaktan seçsin (yakında kısa kalıyor)
	const USLMoveSet* MoveSet = LoadObject<USLMoveSet>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/DA_MoveSet_Swordsman.DA_MoveSet_Swordsman"));
	if (TestNotNull(TEXT("DA_MoveSet_Swordsman"), MoveSet))
	{
		bool bFound = false;
		for (const FSLAttackString& String : MoveSet->Strings)
		{
			if (String.Links.Num() != 1 || String.Links[0].Ability != AbilityClass) continue;
			bFound = true;
			TestTrue(FString::Printf(TEXT("tek saplama uzaktan (min %.0f)"), String.MinRange), String.MinRange >= 350.f);
			TestTrue(FString::Printf(TEXT("tek saplama mıknatıs menzilinde (max %.0f)"), String.MaxRange),
				String.MaxRange <= AbilityClass->GetDefaultObject<USLMeleeAttackAbility>()->GetMagnetRange() * 1.2f);
		}
		TestTrue(TEXT("tek saplama serisi var"), bFound);
	}
	return true;
}
