// Saldırı montajlarının zamanlaması: vuruş penceresi montajın kapanmaya başladığı andan (blend out) önce bitmeli.
// Blend out başlayınca saldırı yeteneği biter ve isabeti dinlemeyi bırakır: pencerenin o andan sonraki kısmı
// hiç hasar vermez (atılma kesiğinin son vuruşu bu yüzden boss'a hasar vermiyordu).

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLAttackMontageTimingTestHelpers
{
	constexpr EAutomationTestFlags MontageTimingTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	constexpr float TimingTolerance = 0.01f;

	bool IsWeaponTrace(const FAnimNotifyEvent& Event)
	{
		return Event.NotifyStateClass && Event.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>();
	}

	// Montaj zamanında her vuruş penceresinin bitişi (montajın kendi notify'ları, yoksa içindeki animasyonlarınki)
	TArray<float> TraceEndTimes(const UAnimMontage* Montage)
	{
		TArray<float> Ends;
		for (const FAnimNotifyEvent& Event : Montage->Notifies)
		{
			if (IsWeaponTrace(Event)) Ends.Add(Event.GetTriggerTime() + Event.GetDuration());
		}
		if (!Ends.IsEmpty()) return Ends;

		for (const FSlotAnimationTrack& Slot : Montage->SlotAnimTracks)
		{
			for (const FAnimSegment& Segment : Slot.AnimTrack.AnimSegments)
			{
				const UAnimSequenceBase* Anim = Segment.GetAnimReference();
				if (!Anim) continue;
				const float Rate = FMath::Max(FMath::Abs(Segment.AnimPlayRate), KINDA_SMALL_NUMBER);
				for (const FAnimNotifyEvent& Event : Anim->Notifies)
				{
					if (!IsWeaponTrace(Event)) continue;
					const float AnimEnd = Event.GetTriggerTime() + Event.GetDuration();
					Ends.Add(Segment.StartPos + (FMath::Min(AnimEnd, Segment.AnimEndTime) - Segment.AnimStartTime) / Rate);
				}
			}
		}
		return Ends;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLAttackTraceBeforeBlendOut, "SoulsLike.Content.AttackMontages.TraceEndsBeforeBlendOut",
	SLAttackMontageTimingTestHelpers::MontageTimingTestFlags)
bool FSLAttackTraceBeforeBlendOut::RunTest(const FString& Parameters)
{
	using namespace SLAttackMontageTimingTestHelpers;
	const IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
	FARFilter Filter;
	Filter.ClassPaths.Add(UAnimMontage::StaticClass()->GetClassPathName());
	Filter.PackagePaths.Add(TEXT("/Game/SoulsLike"));
	Filter.bRecursivePaths = true;
	TArray<FAssetData> Assets;
	Registry.GetAssets(Filter, Assets);

	int32 Checked = 0;
	for (const FAssetData& Asset : Assets)
	{
		const UAnimMontage* Montage = Cast<UAnimMontage>(Asset.GetAsset());
		if (!Montage || !Montage->bEnableAutoBlendOut) continue;
		const TArray<float> Ends = TraceEndTimes(Montage);
		if (Ends.IsEmpty()) continue;

		++Checked;
		const float BlendOutStart = Montage->GetPlayLength() - Montage->BlendOut.GetBlendTime();
		for (const float End : Ends)
		{
			TestTrue(*FString::Printf(TEXT("%s: vuruş penceresi %.2f sn'de bitiyor, kapanış %.2f sn'de başlıyor"),
				*Montage->GetName(), End, BlendOutStart), End <= BlendOutStart + TimingTolerance);
		}
	}
	TestTrue(TEXT("vuruş pencereli montajlar bulundu"), Checked > 10);
	AddInfo(FString::Printf(TEXT("%d saldırı montajı denetlendi"), Checked));
	return true;
}

#endif
