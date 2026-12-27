// Boss skilleri hedefe varır: AI son vuruşa kadar hedefi izler, kök hareketi açık, warp penceresi son vuruşu kapsar.

#include "Abilities/SLMeleeAttackAbility.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "AnimNotifyState_MotionWarping.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLHitTrackingTestHelpers
{
	constexpr EAutomationTestFlags HitTrackingTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	const UAnimMontage* FirstStepMontage(const UClass* AbilityClass)
	{
		const UObject* CDO = AbilityClass ? AbilityClass->GetDefaultObject() : nullptr;
		const FArrayProperty* Prop = CDO ? FindFProperty<FArrayProperty>(AbilityClass, TEXT("Steps")) : nullptr;
		if (!Prop) return nullptr;
		const TArray<FSLAttackStep>& Steps = *Prop->ContainerPtrToValuePtr<TArray<FSLAttackStep>>(CDO);
		return Steps.IsEmpty() ? nullptr : Steps[0].Montage.Get();
	}

	// Son kesiğin başladığı an (montaj sn): önce montajın kendi bildirimleri, yoksa parçaların animasyonları
	float LastTraceStart(const UAnimMontage* Montage)
	{
		float Last = -1.f;
		for (const FAnimNotifyEvent& Notify : Montage->Notifies)
		{
			if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>())
			{
				Last = FMath::Max(Last, Notify.GetTriggerTime());
			}
		}
		if (Last >= 0.f) return Last;
		for (const FSlotAnimationTrack& Slot : Montage->SlotAnimTracks)
		{
			for (const FAnimSegment& Segment : Slot.AnimTrack.AnimSegments)
			{
				const UAnimSequenceBase* Anim = Segment.GetAnimReference();
				if (!Anim) continue;
				for (const FAnimNotifyEvent& Notify : Anim->Notifies)
				{
					if (!Notify.NotifyStateClass || !Notify.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>()) continue;
					const float Rate = FMath::Max(FMath::Abs(Segment.AnimPlayRate), KINDA_SMALL_NUMBER);
					Last = FMath::Max(Last, Segment.StartPos + (Notify.GetTriggerTime() - Segment.AnimStartTime) / Rate);
				}
			}
		}
		return Last;
	}

	float LastWarpEnd(const UAnimMontage* Montage)
	{
		float End = -1.f;
		for (const FAnimNotifyEvent& Notify : Montage->Notifies)
		{
			if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<UAnimNotifyState_MotionWarping>())
			{
				End = FMath::Max(End, Notify.GetTriggerTime() + Notify.GetDuration());
			}
		}
		return End;
	}

	bool AllSegmentsRootMotion(const UAnimMontage* Montage)
	{
		bool bAny = false;
		for (const FSlotAnimationTrack& Slot : Montage->SlotAnimTracks)
		{
			for (const FAnimSegment& Segment : Slot.AnimTrack.AnimSegments)
			{
				const UAnimSequence* Sequence = Cast<UAnimSequence>(Segment.GetAnimReference());
				if (!Sequence || !Sequence->bEnableRootMotion) return false;
				bAny = true;
			}
		}
		return bAny;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLAiTracksUntilLastHit, "SoulsLike.Combat.Warp.AiTracksUntilLastHit",
	SLHitTrackingTestHelpers::HitTrackingTestFlags)
bool FSLAiTracksUntilLastHit::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("oyuncu ilk kesikte bırakır"), USLMeleeAttackAbility::KeepsTrackingAfterWindup(true, 3));
	TestFalse(TEXT("tek vuruşlu AI ilk kesikte bırakır"), USLMeleeAttackAbility::KeepsTrackingAfterWindup(false, 1));
	TestTrue(TEXT("çok vuruşlu AI son kesiğe kadar izler"), USLMeleeAttackAbility::KeepsTrackingAfterWindup(false, 3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossSkillsReachTarget, "SoulsLike.Boss.Skills.WarpCoversAllHits",
	SLHitTrackingTestHelpers::HitTrackingTestFlags)
bool FSLBossSkillsReachTarget::RunTest(const FString& Parameters)
{
	using namespace SLHitTrackingTestHelpers;
	for (const TCHAR* Name : { TEXT("GA_Boss_Flurry"), TEXT("GA_Boss_Skill6"), TEXT("GA_Boss_Skill9"),
		TEXT("GA_Boss_Skill11"), TEXT("GA_Boss_Iai") })
	{
		const FString Path = FString::Printf(TEXT("/Game/SoulsLike/Enemies/EnemyAbility/%s.%s_C"), Name, Name);
		const UAnimMontage* Montage = FirstStepMontage(LoadClass<USLMeleeAttackAbility>(nullptr, *Path));
		if (!TestNotNull(Name, Montage)) continue;

		// Kök hareketi kapalıysa kapsül yerinde kalır, kılıç 4-5 m ötede savrulur
		TestTrue(FString::Printf(TEXT("%s kök hareketi açık"), Name), AllSegmentsRootMotion(Montage));

		const float LastHit = LastTraceStart(Montage);
		const float WarpEnd = LastWarpEnd(Montage);
		TestTrue(FString::Printf(TEXT("%s warp %.2f son kesiğe %.2f kadar sürer"), Name, WarpEnd, LastHit),
			LastHit >= 0.f && WarpEnd >= LastHit - 0.02f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLWarpMinAdvance, "SoulsLike.Combat.Warp.CloseTargetStillAdvances",
	SLHitTrackingTestHelpers::HitTrackingTestFlags)
bool FSLWarpMinAdvance::RunTest(const FString& Parameters)
{
	FVector Facing;
	// Menzil içindeki hedef (150 cm, menzil 200): en az ilerleme 120 ama hedefin 80 cm önünde durur -> 70 cm ilerler
	TestTrue(TEXT("yakında da ilerler"), USLMeleeAttackAbility::ComputeWarpLocation(FVector::ZeroVector, FVector(150, 0, 0), 200.f, 0.f, Facing, 120.f)
		.Equals(FVector(70, 0, 0), 0.5f));
	// Uzak hedef: menzil kuralı değişmez
	TestTrue(TEXT("uzakta menzilde durur"), USLMeleeAttackAbility::ComputeWarpLocation(FVector::ZeroVector, FVector(500, 0, 0), 110.f, 0.f, Facing, 120.f)
		.Equals(FVector(390, 0, 0), 0.5f));

	// Skill 9 yakındayken de kök hareketiyle üstüne gelir
	const UClass* Skill9 = LoadClass<USLMeleeAttackAbility>(nullptr, TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Skill9.GA_Boss_Skill9_C"));
	const USLMeleeAttackAbility* CDO = Skill9 ? Skill9->GetDefaultObject<USLMeleeAttackAbility>() : nullptr;
	if (!TestTrue(TEXT("GA_Boss_Skill9"), CDO && !CDO->GetSteps().IsEmpty())) return false;
	TestTrue(TEXT("skill 9 en az 100 cm ilerler"), CDO->GetSteps()[0].WarpMinAdvance >= 100.f);
	TestTrue(TEXT("skill 9 oyuncuya 120 cm'den yakına gelir"), CDO->GetSteps()[0].WarpStopDistance <= 120.f);
	return true;
}

#endif
