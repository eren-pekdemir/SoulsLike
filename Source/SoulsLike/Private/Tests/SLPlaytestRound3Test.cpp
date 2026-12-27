// Oynanış testi 3. tur: kırmızıdan kaçışın cevabı infaz değil, bitirici kamerası omuz üstünden,
// atılma/düz vuruşlar warp ile hedefe varır, boss sıçramasında hayalet yok.

#include "Abilities/SLEvadeCounterAbility.h"
#include "Abilities/SLFinisherAbility.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "Abilities/SLRetreatHopAbility.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLAttributeSet.h"
#include "Animation/AnimMontage.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "AnimNotifyState_MotionWarping.h"
#include "RootMotionModifier.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "Misc/AutomationTest.h"
#include "SLGameplayTags.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLPlaytestRound3Helpers
{
	constexpr EAutomationTestFlags Round3TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	bool IsAbilityActive(const UAbilitySystemComponent* ASC, const UClass* Class)
	{
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.IsActive() && Spec.Ability && Spec.Ability->GetClass()->IsChildOf(Class)) return true;
		}
		return false;
	}

	// İlk vuruş penceresi (başı, sonu) ve ondan önce başlayan, konum warp'layan pencereler
	struct FLungeWindows
	{
		float TraceStart = -1.f;
		float TraceEnd = -1.f;
		TArray<FVector2f> Warps;
	};

	FLungeWindows FindLungeWindows(const UAnimMontage* Montage)
	{
		FLungeWindows Out;
		for (const FAnimNotifyEvent& Notify : Montage->Notifies)
		{
			if (Cast<USLAnimNotifyState_WeaponTrace>(Notify.NotifyStateClass)
				&& (Out.TraceStart < 0.f || Notify.GetTriggerTime() < Out.TraceStart))
			{
				Out.TraceStart = Notify.GetTriggerTime();
				Out.TraceEnd = Notify.GetEndTriggerTime();
			}
		}
		for (const FAnimNotifyEvent& Notify : Montage->Notifies)
		{
			const UAnimNotifyState_MotionWarping* Warp = Cast<UAnimNotifyState_MotionWarping>(Notify.NotifyStateClass);
			const URootMotionModifier_Warp* Modifier = Warp ? Cast<URootMotionModifier_Warp>(Warp->RootMotionModifier) : nullptr;
			if (Modifier && Modifier->bWarpTranslation && Notify.GetTriggerTime() <= Out.TraceStart + 0.01f)
			{
				Out.Warps.Add(FVector2f(Notify.GetTriggerTime(), Notify.GetEndTriggerTime()));
			}
		}
		return Out;
	}

	// Klibin ileri (RPG paketi +Y) kök hareketi
	float ForwardMotion(const UAnimMontage* Montage, float Start, float End)
	{
		if (End <= Start) return 0.f;
		return Montage->ExtractRootMotionFromTrackRange(Start, End, FAnimExtractContext()).GetTranslation().Y;
	}

	void GatherSteps(const TCHAR* Path, TArray<FSLAttackStep>& Out)
	{
		const UClass* Class = LoadClass<USLMeleeAttackAbility>(nullptr, Path);
		const USLMeleeAttackAbility* Ability = Class ? Class->GetDefaultObject<USLMeleeAttackAbility>() : nullptr;
		if (!Ability) return;
		Out.Append(Ability->GetSteps());
		Out.Append(Ability->GetExtraChainSteps());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLCounterNeverExecutes, "SoulsLike.Combat.EvadeSlash.CounterNeverExecutes",
	SLPlaytestRound3Helpers::Round3TestFlags)
bool FSLCounterNeverExecutes::RunTest(const FString& Parameters)
{
	using namespace SLPlaytestRound3Helpers;
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	UClass* CounterClass = LoadClass<UGameplayAbility>(nullptr, TEXT("/Game/SoulsLike/GAS/Ability/GA_Player_EvadeCounter.GA_Player_EvadeCounter_C"));
	UClass* FinisherClass = LoadClass<UGameplayAbility>(nullptr, TEXT("/Game/SoulsLike/GAS/Ability/GA_Finisher.GA_Finisher_C"));
	UClass* SlamClass = LoadClass<UGameplayAbility>(nullptr, TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_AirSlam.GA_Boss_AirSlam_C"));
	if (!TestTrue(TEXT("sınıflar"), PlayerClass && BossClass && CounterClass && FinisherClass && SlamClass)) return false;

	// Boss infaz menzilinde, oyuncuya bakıyor
	ASLPlayerCharacter* Player = World.Get()->SpawnActor<ASLPlayerCharacter>(PlayerClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(170, 0, 100), FRotator(0, 180, 0), Params);
	if (!TestTrue(TEXT("oyuncu ve boss"), Player && Boss)) return false;
	UAbilitySystemComponent* PlayerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player);
	UAbilitySystemComponent* BossASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	PlayerASC->InitAbilityActorInfo(Player, Player);
	BossASC->InitAbilityActorInfo(Boss, Boss);
	Player->GetMesh()->InitAnim(true);
	Boss->GetMesh()->InitAnim(true);
	PlayerASC->GiveAbility(FGameplayAbilitySpec(CounterClass));
	PlayerASC->GiveAbility(FGameplayAbilitySpec(FinisherClass));

	// Boss kırmızı vuruşta, Sha Chi'si bitmek üzere: kaçış onu tüketir
	const FGameplayAbilitySpecHandle Slam = BossASC->GiveAbility(FGameplayAbilitySpec(SlamClass));
	if (USLMeleeAttackAbility* SlamInstance = Cast<USLMeleeAttackAbility>(BossASC->FindAbilitySpecFromHandle(Slam)->GetPrimaryInstance()))
	{
		SlamInstance->SetColorOverride(ESLAttackColor::Red);
	}
	BossASC->TryActivateAbility(Slam);
	BossASC->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), 5.f);

	Player->OnAttackEvaded(Boss);
	TestTrue(TEXT("boss tükendi (infaz edilebilir)"), Boss->IsExhausted());
	TestTrue(TEXT("kaçışın cevabı slash karşı kesiği"), IsAbilityActive(PlayerASC, CounterClass));
	TestFalse(TEXT("infaz/fatal başlamadı"), IsAbilityActive(PlayerASC, FinisherClass));
	TestFalse(TEXT("boss infaz edilmiyor"), BossASC->HasMatchingGameplayTag(SLGameplayTags::State_BeingExecuted));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFinisherShotOverShoulder, "SoulsLike.Combat.Finisher.ShotOverAttackerShoulder",
	SLPlaytestRound3Helpers::Round3TestFlags)
bool FSLFinisherShotOverShoulder::RunTest(const FString& Parameters)
{
	// Kurban orijinde, saldıran +X'te. Kamera saldıranın omzunun arkasından, alçaktan kurbana bakar
	const FVector Focus(60.f, 0.f, 0.f);
	const FVector Line(1.f, 0.f, 0.f);
	const FVector Shot = USLFinisherAbility::ComputeShotLocation(Focus, Line, 1.f, 200.f, -15.f, 35.f);
	TestTrue(FString::Printf(TEXT("saldıranın arkasında (x %.0f)"), Shot.X), Shot.X > 150.f);
	TestTrue(FString::Printf(TEXT("yanda, omuz hizası (y %.0f)"), Shot.Y), FMath::Abs(Shot.Y) > 100.f);
	TestEqual(TEXT("alçak açı"), static_cast<float>(Shot.Z), -15.f, 0.01f);
	TestEqual(TEXT("odaktan uzaklık"), static_cast<float>(FVector::Dist2D(Shot, Focus)), 200.f, 0.5f);
	TestTrue(TEXT("öbür yan"), USLFinisherAbility::ComputeShotLocation(Focus, Line, -1.f, 200.f, -15.f, 35.f).Y * Shot.Y < 0.f);

	// Darbe boyunca kamera kurbana süzülür
	const FVector Start(300.f, 0.f, 0.f);
	TestEqual(TEXT("başta yerinde"), USLFinisherAbility::PushInLocation(Start, Focus, 60.f, 0.f), Start);
	TestEqual(TEXT("sonda 60 cm yakın"), static_cast<float>(FVector::Dist(USLFinisherAbility::PushInLocation(Start, Focus, 60.f, 1.f), Focus)),
		static_cast<float>(FVector::Dist(Start, Focus)) - 60.f, 0.5f);

	// İçerik: dar açı, omuz üstü ve yaklaşma açık
	const UClass* FinisherClass = LoadClass<USLFinisherAbility>(nullptr, TEXT("/Game/SoulsLike/GAS/Ability/GA_Finisher.GA_Finisher_C"));
	const USLFinisherAbility* Finisher = FinisherClass ? FinisherClass->GetDefaultObject<USLFinisherAbility>() : nullptr;
	if (!TestNotNull(TEXT("GA_Finisher"), Finisher)) return false;
	TestTrue(FString::Printf(TEXT("dar görüş (%.0f)"), Finisher->GetCameraFOV()), Finisher->GetCameraFOV() <= 55.f);
	TestTrue(FString::Printf(TEXT("omuz açısı (%.0f)"), Finisher->GetCameraBehindAngle()), Finisher->GetCameraBehindAngle() >= 20.f);
	TestTrue(FString::Printf(TEXT("yaklaşma (%.0f)"), Finisher->GetCameraPushIn()), Finisher->GetCameraPushIn() > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLWarpCarriesLunge, "SoulsLike.Content.AttackMontages.WarpCarriesTheLunge",
	SLPlaytestRound3Helpers::Round3TestFlags)
bool FSLWarpCarriesLunge::RunTest(const FString& Parameters)
{
	// Warp yalnızca kendi penceresindeki kök hareketini ölçekler. Pencerede neredeyse hiç (ya da geriye) hareket
	// yoksa o titreşimi hedefe kadar büyütür: karakter ışınlanır ya da yerinde kalır, asıl atılım warp'sız gelir.
	// Atılma saldırısı önce hedefe sıçrayıp sonra 4 m öteye kayıyordu; bazı düz vuruşlar uzaktan sallanıp değmiyordu.
	using namespace SLPlaytestRound3Helpers;
	TArray<FSLAttackStep> Steps;
	for (const TCHAR* Path : {
		TEXT("/Game/SoulsLike/GAS/Ability/GA_1H_DashAttack.GA_1H_DashAttack_C"),
		TEXT("/Game/SoulsLike/GAS/Ability/GA_1H_LightAttack.GA_1H_LightAttack_C"),
		TEXT("/Game/SoulsLike/GAS/Ability/GA_1H_HeavyAttack.GA_1H_HeavyAttack_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Light.GA_Boss_Light_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Heavy.GA_Boss_Heavy_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Enemy_1H_Light.GA_Enemy_1H_Light_C"),
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Enemy_1H_Heavy.GA_Enemy_1H_Heavy_C") })
	{
		GatherSteps(Path, Steps);
	}
	TSet<const UAnimMontage*> Checked;
	for (const FSLAttackStep& Step : Steps)
	{
		const UAnimMontage* Montage = Step.Montage;
		if (!Montage || Checked.Contains(Montage)) continue;
		Checked.Add(Montage);
		const FLungeWindows Windows = FindLungeWindows(Montage);
		if (Windows.TraceStart < 0.f || Windows.Warps.IsEmpty()) continue;

		const float Begin = Windows.Warps[0].X;
		const float Lunge = ForwardMotion(Montage, Begin, Windows.TraceEnd);
		if (Lunge < 40.f) continue;   // yerinde vuruş: taşınacak atılım yok
		float Warped = 0.f;
		for (const FVector2f& Warp : Windows.Warps)
		{
			Warped += ForwardMotion(Montage, FMath::Max(Warp.X, Begin), FMath::Min(Warp.Y, Windows.TraceEnd));
		}
		// Warp'a ölçekleyecek gerçek bir ilerleme kalsın (vuruşun kendi adımı warp'sız da olabilir)
		TestTrue(FString::Printf(TEXT("%s: atılımın warp'lı kısmı %.0f / %.0f cm"), *Montage->GetName(), Warped, Lunge),
			Warped >= 0.4f * Lunge && Warped >= 30.f);
	}
	TestTrue(FString::Printf(TEXT("montajlar bulundu (%d)"), Checked.Num()), Checked.Num() > 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossHopNoGhost, "SoulsLike.Content.BossHop.NoGhostTrail",
	SLPlaytestRound3Helpers::Round3TestFlags)
bool FSLBossHopNoGhost::RunTest(const FString& Parameters)
{
	const UClass* HopClass = LoadClass<USLRetreatHopAbility>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_RetreatHop.GA_Boss_RetreatHop_C"));
	const USLRetreatHopAbility* Hop = HopClass ? HopClass->GetDefaultObject<USLRetreatHopAbility>() : nullptr;
	if (!TestNotNull(TEXT("GA_Boss_RetreatHop"), Hop)) return false;
	TestEqual(TEXT("sıçrayışta mavi hayalet izi yok"), Hop->GetGhostCount(), 0);
	return true;
}

#endif
