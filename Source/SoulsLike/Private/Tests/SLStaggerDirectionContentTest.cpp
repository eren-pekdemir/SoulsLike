// Vurulma yönü: bu paketteki AS_Hit_F_* karakteri ileri (öne) iter = arkadan vurulma,
// AS_Hit_B_* geri iter = önden vurulma. GA_HitReact böyle eşli; GA_Stagger da aynı olmalı.

#include "Abilities/SLHitReactAbility.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLStaggerDirTestHelpers
{
	constexpr EAutomationTestFlags StaggerDirTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	const UAnimSequence* StaggerDirAnim(const UObject* Ability, const TCHAR* ListName, int32 Index = 0)
	{
		const FProperty* Prop = FindFProperty<FProperty>(Ability->GetClass(), ListName);
		const TArray<TObjectPtr<UAnimMontage>>* List = Prop ? Prop->ContainerPtrToValuePtr<TArray<TObjectPtr<UAnimMontage>>>(Ability) : nullptr;
		if (!List || !List->IsValidIndex(Index) || !(*List)[Index]) return nullptr;
		const UAnimMontage* M = (*List)[Index];
		if (M->SlotAnimTracks.IsEmpty() || M->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty()) return nullptr;
		return Cast<UAnimSequence>(M->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLStaggerDirection, "SoulsLike.Content.HitDirection.StaggerMatchesHitReact",
	SLStaggerDirTestHelpers::StaggerDirTestFlags)
bool FSLStaggerDirection::RunTest(const FString& Parameters)
{
	using namespace SLStaggerDirTestHelpers;
	UClass* HitClass = LoadClass<USLHitReactAbility>(nullptr, TEXT("/Game/SoulsLike/GAS/Ability/GA_HitReact.GA_HitReact_C"));
	UClass* StaggerClass = LoadClass<USLHitReactAbility>(nullptr, TEXT("/Game/SoulsLike/GAS/Ability/GA_Stagger.GA_Stagger_C"));
	if (!TestTrue(TEXT("GA_HitReact ve GA_Stagger"), HitClass && StaggerClass)) return false;
	const UObject* Hit = HitClass->GetDefaultObject();
	const UObject* Stagger = StaggerClass->GetDefaultObject();

	auto NameOf = [](const UAnimSequence* A) { return A ? A->GetName() : FString(TEXT("-")); };
	TestTrue(*FString::Printf(TEXT("vurulma önden: geri iten (%s)"), *NameOf(StaggerDirAnim(Hit, TEXT("FrontMontages")))),
		NameOf(StaggerDirAnim(Hit, TEXT("FrontMontages"))).StartsWith(TEXT("AS_Hit_B")));
	TestTrue(*FString::Printf(TEXT("sendeleme önden: geri iten (%s)"), *NameOf(StaggerDirAnim(Stagger, TEXT("FrontMontages")))),
		NameOf(StaggerDirAnim(Stagger, TEXT("FrontMontages"))).StartsWith(TEXT("AS_Hit_B")));
	TestTrue(*FString::Printf(TEXT("sendeleme arkadan: öne iten (%s)"), *NameOf(StaggerDirAnim(Stagger, TEXT("BackMontages")))),
		NameOf(StaggerDirAnim(Stagger, TEXT("BackMontages"))).StartsWith(TEXT("AS_Hit_F")));
	TestEqual(TEXT("sendeleme soldan = vurulma soldan"), NameOf(StaggerDirAnim(Stagger, TEXT("LeftMontages"))), NameOf(StaggerDirAnim(Hit, TEXT("LeftMontages"))));
	TestEqual(TEXT("sendeleme sağdan = vurulma sağdan"), NameOf(StaggerDirAnim(Stagger, TEXT("RightMontages"))), NameOf(StaggerDirAnim(Hit, TEXT("RightMontages"))));

	// Sendeleyen/tükenmiş boss vurulunca gözle görülür geri gitsin: önden sendeleme kök hareketli ve uzun
	const UAnimSequence* Front = StaggerDirAnim(Stagger, TEXT("FrontMontages"));
	TestTrue(TEXT("önden sendeleme kök hareketli"), Front && Front->bEnableRootMotion);
	TestTrue(TEXT("önden sendeleme en az 1 sn"), Front && Front->GetPlayLength() >= 1.f);
	return true;
}

#endif
