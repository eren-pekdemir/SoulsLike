// Yeni oyuncu animasyonları: eski duruş korunur, slash kırmızıdan kaçış karşı kesiği, takla art arda kaçış.

#include "Abilities/SLDashAbility.h"
#include "Abilities/SLEvadeCounterAbility.h"
#include "Animation/AnimMontage.h"
#include "Animation/BlendSpace.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "Abilities/SLDodgeRules.h"
#include "Characters/SLPlayerCharacter.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Misc/AutomationTest.h"
#include "SLGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLEvadeAnimContentTestHelpers
{
	constexpr EAutomationTestFlags EvadeAnimContentTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	const TCHAR* EvadeAnimPlayerPath = TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C");
	const TCHAR* EvadeAnimCounterPath = TEXT("/Game/SoulsLike/GAS/Ability/GA_Player_EvadeCounter.GA_Player_EvadeCounter_C");
	const TCHAR* EvadeAnimIdlePath = TEXT("/Game/SoulsLike/Animations/Player/AS_Player_Idle.AS_Player_Idle");
	const TCHAR* EvadeAnimRollPath = TEXT("/Game/SoulsLike/Animations/Player/AS_Player_Roll2.AS_Player_Roll2");

	template <typename T>
	const T* EvadeAnimProperty(const UObject* Object, const TCHAR* Name)
	{
		const FProperty* Prop = Object ? FindFProperty<FProperty>(Object->GetClass(), Name) : nullptr;
		return Prop ? Prop->ContainerPtrToValuePtr<T>(Object) : nullptr;
	}

	const UAnimSequenceBase* FirstSegmentAnim(const UAnimMontage* Montage)
	{
		if (!Montage || Montage->SlotAnimTracks.IsEmpty() || Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty()) return nullptr;
		return Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference();
	}

	int32 CountTraces(const UAnimMontage* Montage)
	{
		int32 Count = 0;
		for (const FAnimNotifyEvent& Event : Montage->Notifies)
		{
			if (Cast<USLAnimNotifyState_WeaponTrace>(Event.NotifyStateClass)) ++Count;
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeCounterContent, "SoulsLike.Content.EvadeAnims.CounterSlash",
	SLEvadeAnimContentTestHelpers::EvadeAnimContentTestFlags)
bool FSLEvadeCounterContent::RunTest(const FString& Parameters)
{
	using namespace SLEvadeAnimContentTestHelpers;
	UClass* CounterClass = LoadClass<USLEvadeCounterAbility>(nullptr, EvadeAnimCounterPath);
	if (!TestNotNull(TEXT("GA_Player_EvadeCounter"), CounterClass)) return false;
	const USLEvadeCounterAbility* CDO = CounterClass->GetDefaultObject<USLEvadeCounterAbility>();
	if (!TestEqual(TEXT("tek adım"), CDO->GetSteps().Num(), 1)) return false;
	const UAnimMontage* Montage = CDO->GetSteps()[0].Montage;
	if (!TestNotNull(TEXT("slash montajı"), Montage)) return false;
	TestEqual(TEXT("üç kesik"), CountTraces(Montage), 3);
	TestTrue(TEXT("slash animasyonundan"), FirstSegmentAnim(Montage) && FirstSegmentAnim(Montage)->GetName() == TEXT("AS_Player_EvadeSlash"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeIdleContent, "SoulsLike.Content.EvadeAnims.IdleIsOriginal",
	SLEvadeAnimContentTestHelpers::EvadeAnimContentTestFlags)
bool FSLEvadeIdleContent::RunTest(const FString& Parameters)
{
	using namespace SLEvadeAnimContentTestHelpers;
	// Person_3 duruşu beğenilmedi: oyuncu eski (paketin) duruşuna döner, serbest ve kilitli
	const UAnimSequence* Person3 = LoadObject<UAnimSequence>(nullptr, EvadeAnimIdlePath);
	auto UsesPerson3 = [Person3](const UBlendSpace* Space)
	{
		if (!Space || !Person3) return false;
		for (const FBlendSample& Sample : Space->GetBlendSamples())
		{
			if (Sample.Animation == Person3) return true;
		}
		return false;
	};
	auto HasSample = [](const UBlendSpace* Space, const TCHAR* AnimName)
	{
		if (!Space) return false;
		for (const FBlendSample& Sample : Space->GetBlendSamples())
		{
			if (Sample.Animation && Sample.Animation->GetName() == AnimName) return true;
		}
		return false;
	};
	UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, EvadeAnimPlayerPath);
	const ASLPlayerCharacter* Player = PlayerClass ? PlayerClass->GetDefaultObject<ASLPlayerCharacter>() : nullptr;
	if (!TestNotNull(TEXT("oyuncu"), Player)) return false;
	TestTrue(TEXT("serbest duruş eski"), HasSample(Player->GetFreeBlendSpace(), TEXT("AS_1Hand_Base_Stand_Idle_A_1")));
	TestFalse(TEXT("serbestte Person_3 yok"), UsesPerson3(Player->GetFreeBlendSpace()));
	TestFalse(TEXT("kilitlide Person_3 yok"), UsesPerson3(Player->GetStrafeBlendSpace()));
	const UBlendSpace* TwoHand = LoadObject<UBlendSpace>(nullptr, TEXT("/Game/SoulsLike/Animations/Player/BS_2H_Free.BS_2H_Free"));
	TestTrue(TEXT("iki el duruşu eski"), HasSample(TwoHand, TEXT("AS_2Hand_Base_Stand_Idle_A_1")));
	TestFalse(TEXT("iki elde Person_3 yok"), UsesPerson3(TwoHand));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeRollContent, "SoulsLike.Content.EvadeAnims.RollIsTakla",
	SLEvadeAnimContentTestHelpers::EvadeAnimContentTestFlags)
bool FSLEvadeRollContent::RunTest(const FString& Parameters)
{
	using namespace SLEvadeAnimContentTestHelpers;
	UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, EvadeAnimPlayerPath);
	if (!TestNotNull(TEXT("BP_SLPlayer"), PlayerClass)) return false;
	const TSubclassOf<UGameplayAbility>* Dodge = EvadeAnimProperty<TSubclassOf<UGameplayAbility>>(PlayerClass->GetDefaultObject(), TEXT("DodgeAbility"));
	const UObject* Dash = Dodge && *Dodge ? (*Dodge)->GetDefaultObject() : nullptr;
	if (!TestTrue(TEXT("kaçış yeteneği dash"), Dash && Dash->IsA<USLDashAbility>())) return false;
	const TArray<TObjectPtr<UAnimMontage>>* Rolls = EvadeAnimProperty<TArray<TObjectPtr<UAnimMontage>>>(Dash, TEXT("RollMontages"));
	if (!TestTrue(TEXT("ileri takla montajı var"), Rolls && Rolls->Num() > 0 && (*Rolls)[0])) return false;
	const UAnimSequenceBase* Anim = FirstSegmentAnim((*Rolls)[0]);
	TestTrue(TEXT("ileri takla yeni animasyon"), Anim && Anim->GetPathName() == EvadeAnimRollPath);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeRollReadable, "SoulsLike.Content.EvadeAnims.RollIsReadable",
	SLEvadeAnimContentTestHelpers::EvadeAnimContentTestFlags)
bool FSLEvadeRollReadable::RunTest(const FString& Parameters)
{
	// Takla animasyonu hareket süresine sığdırılır; çok sıkışırsa takla atıldığı belli olmaz
	const UAnimMontage* Roll = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Animations/Player/AM_Player_Roll2.AM_Player_Roll2"));
	if (!TestNotNull(TEXT("AM_Player_Roll2"), Roll)) return false;
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	const float Rate = SLDodgeRules::RollMontageRate(Roll->GetPlayLength(), Feel->RollDuration, Feel->RollAnimTravelFraction);
	TestTrue(*FString::Printf(TEXT("takla en fazla 1.8 kat hızlı (şu an %.2f)"), Rate), Rate <= 1.8f);
	// Takla çömelik biter: ayağa kalkış yumuşak karışsın, birden fırlamasın
	TestTrue(*FString::Printf(TEXT("çıkış geçişi en az 0.3 sn (şu an %.2f)"), Roll->BlendOut.GetBlendTime()), Roll->BlendOut.GetBlendTime() >= 0.3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLEvadeCounterPace, "SoulsLike.Content.EvadeAnims.CounterPace",
	SLEvadeAnimContentTestHelpers::EvadeAnimContentTestFlags)
bool FSLEvadeCounterPace::RunTest(const FString& Parameters)
{
	using namespace SLEvadeAnimContentTestHelpers;
	UClass* CounterClass = LoadClass<USLEvadeCounterAbility>(nullptr, EvadeAnimCounterPath);
	if (!TestNotNull(TEXT("GA_Player_EvadeCounter"), CounterClass)) return false;
	const USLEvadeCounterAbility* CDO = CounterClass->GetDefaultObject<USLEvadeCounterAbility>();
	const float* Rate = EvadeAnimProperty<float>(CDO, TEXT("PlayRate"));
	const UAnimMontage* Montage = CDO->GetSteps().IsEmpty() ? nullptr : CDO->GetSteps()[0].Montage.Get();
	if (!TestTrue(TEXT("hız ve montaj"), Rate && *Rate > 0.f && Montage)) return false;
	const float Seconds = Montage->GetPlayLength() / *Rate;
	TestTrue(*FString::Printf(TEXT("üç kesik 1.3-1.55 sn sürer (şu an %.2f)"), Seconds), Seconds >= 1.3f && Seconds <= 1.55f);
	return true;
}

#endif
