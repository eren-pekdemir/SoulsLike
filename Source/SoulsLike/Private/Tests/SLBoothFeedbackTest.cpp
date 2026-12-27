// Galeri geri bildirimi (2026-12-05): bölmelerde boss vurabileceği yere kadar yaklaşır, Skill 11
// başında kesik çıkmaz, Jump B iner inmez toz kalkar.

#include "Abilities/SLMeleeAttackAbility.h"
#include "Abilities/SLRetreatHopAbility.h"
#include "Abilities/SLSkillAbility.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "Animation/AnimMontage.h"
#include "AnimNotifyState_MotionWarping.h"
#include "RootMotionModifier.h"
#include "Combat/SLCombatComponent.h"
#include "AI/SLBossRules.h"
#include "AI/SLMoveSet.h"
#include "Characters/SLEnemyCharacter.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLBoothFeedbackTestHelpers
{
	constexpr EAutomationTestFlags BoothTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	// Dalış ve kılıç çağırma vuruşla değil kendi yoluyla yetişir: menzil sınırı onlarda geçerli değil
	bool ReachesOnItsOwn(const UClass* Ability)
	{
		const FString Name = GetNameSafe(Ability);
		return Name.Contains(TEXT("AirSlam")) || Name.Contains(TEXT("FlyingSwords"));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLTestLoopApproaches, "SoulsLike.Boss.TestLoop.ApproachesBeforeAttacking",
	SLBoothFeedbackTestHelpers::BoothTestFlags)
bool FSLTestLoopApproaches::RunTest(const FString& Parameters)
{
	// 7 m uzaktan hafif kombo boşa gider: önce yaklaşır
	TestFalse(TEXT("uzaktan başlamaz"), SLBossRules::CanStartLink(700.f, 220.f));
	TestTrue(TEXT("menzilde başlar"), SLBossRules::CanStartLink(180.f, 220.f));
	TestTrue(TEXT("tam sınırda başlar"), SLBossRules::CanStartLink(220.f, 220.f));

	// MoveToActor durma mesafesine iki kapsülü de ekler: merkezden menzilin %80'inde durması için düşülür
	TestEqual(TEXT("uzun menzil"), SLBossRules::ApproachAcceptance(220.f, 40.f, 35.f), 101.f, 0.01f);
	TestEqual(TEXT("kısa menzil"), SLBossRules::ApproachAcceptance(120.f, 40.f, 35.f), 21.f, 0.01f);
	TestEqual(TEXT("çok kısa: dokunana kadar"), SLBossRules::ApproachAcceptance(60.f, 40.f, 35.f), 0.f, 0.01f);
	// Durduğu yer menzil içinde kalır (yoksa saldırı hiç başlamaz)
	TestTrue(TEXT("durunca başlar"), SLBossRules::CanStartLink(SLBossRules::ApproachAcceptance(120.f, 40.f, 35.f) + 40.f + 35.f, 120.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLGalleryBoothRanges, "SoulsLike.Gallery.BoothRangesWithinReach",
	SLBoothFeedbackTestHelpers::BoothTestFlags)
bool FSLGalleryBoothRanges::RunTest(const FString& Parameters)
{
	const USLMoveSet* Gallery = LoadObject<USLMoveSet>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/DA_MoveSet_Gallery.DA_MoveSet_Gallery"));
	if (!TestNotNull(TEXT("galeri hamle seti"), Gallery)) return false;

	for (const FSLAttackString& String : Gallery->Strings)
	{
		if (!TestFalse(*FString::Printf(TEXT("%s halkası var"), *String.Name.ToString()), String.Links.IsEmpty())) continue;
		const UClass* First = String.Links[0].Ability;
		if (!First || SLBoothFeedbackTestHelpers::ReachesOnItsOwn(First)) continue;
		// İlk vuruşun mıknatısı oyuncuya yetişmeli; yoksa ilk adım ıskalar ve kombo kesilir
		const float Magnet = First->GetDefaultObject<USLMeleeAttackAbility>()->GetMagnetRange();
		TestTrue(*FString::Printf(TEXT("%s menzili %.0f <= mıknatıs %.0f"), *String.Name.ToString(), String.MaxRange, Magnet),
			String.MaxRange <= Magnet);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSkill11NoOpeningSlash, "SoulsLike.Gallery.Skill11HasNoOpeningSlash",
	SLBoothFeedbackTestHelpers::BoothTestFlags)
bool FSLSkill11NoOpeningSlash::RunTest(const FString& Parameters)
{
	const UClass* Skill11 = LoadClass<USLSkillAbility>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Skill11.GA_Boss_Skill11_C"));
	if (!TestNotNull(TEXT("Skill 11"), Skill11)) return false;
	// Kesik yayı yok; vuruş değince darbe efekti (PlayHitImpact) çıkar
	TestNull(TEXT("başta kesik çıkmaz"), Skill11->GetDefaultObject<USLSkillAbility>()->GetSkillSlashEffect());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRetreatLandDust, "SoulsLike.Boss.RetreatHop.LandsWithDust",
	SLBoothFeedbackTestHelpers::BoothTestFlags)
bool FSLRetreatLandDust::RunTest(const FString& Parameters)
{
	const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	const ASLEnemyCharacter* Defaults = BossClass ? BossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
	if (!TestNotNull(TEXT("boss"), Defaults)) return false;
	const USLRetreatHopAbility* Hop = nullptr;
	for (const TSubclassOf<UGameplayAbility>& Ability : Defaults->GetStartupAbilities())
	{
		if (Ability && Ability->IsChildOf<USLRetreatHopAbility>()) Hop = Ability->GetDefaultObject<USLRetreatHopAbility>();
	}
	if (!TestNotNull(TEXT("geri sekme"), Hop)) return false;
	// Kendi iniş efekti yoksa dash tozu
	TestFalse(TEXT("inişte toz var"), Hop->GetLandEffect().IsNull());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLWarpSideOffset, "SoulsLike.Combat.Magnet.SideOffsetPutsTargetInBladePath",
	SLBoothFeedbackTestHelpers::BoothTestFlags)
bool FSLWarpSideOffset::RunTest(const FString& Parameters)
{
	// Boss +X'e bakıyor, hedef 5 m önde
	const FVector Avatar(0.f, 0.f, 0.f);
	const FVector Target(500.f, 0.f, 0.f);
	FVector Facing;
	TestTrue(TEXT("kaydırma yok: tam karşısı"),
		USLMeleeAttackAbility::ComputeWarpLocation(Avatar, Target, 110.f, 0.f, Facing).Equals(FVector(390.f, 0.f, 0.f), 0.5f));
	TestTrue(TEXT("kaydırma yok: hedefe bakar"), Facing.Equals(FVector(1.f, 0.f, 0.f), 0.01f));

	// Kılıç sağdan geçiyor: hedef 110 önde, 60 sağda kalmalı. Boss çizgide durur, biraz sola döner
	// (her karede yeniden hesaplanınca hedefin etrafında dönmesin)
	const FVector Location = USLMeleeAttackAbility::ComputeWarpLocation(Avatar, Target, 110.f, 60.f, Facing);
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Facing);
	TestEqual(TEXT("hedef 110 önde"), FVector::DotProduct(Target - Location, Facing), 110.0, 0.5);
	TestEqual(TEXT("hedef 60 sağda"), FVector::DotProduct(Target - Location, Right), 60.0, 0.5);
	TestEqual(TEXT("çizgiden çıkmaz"), Location.Y, 0.0, 0.5);
	// Aynı yerden yeniden hesaplamak aynı sonucu verir (yörünge yok)
	FVector FacingAgain;
	TestTrue(TEXT("sabit nokta"), USLMeleeAttackAbility::ComputeWarpLocation(Location, Target, 110.f, 60.f, FacingAgain)
		.Equals(Location, 1.f) && FacingAgain.Equals(Facing, 0.01f));

	// Zaten yakınsa geri itilmez, yerinde döner
	TestTrue(TEXT("yakınsa yerinde"),
		USLMeleeAttackAbility::ComputeWarpLocation(Avatar, FVector(80.f, 0.f, 0.f), 110.f, 0.f, Facing).Equals(FVector(5.f, 0.f, 0.f), 0.5f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSkill11SideOffset, "SoulsLike.Gallery.Skill11AimsBladeAtTarget",
	SLBoothFeedbackTestHelpers::BoothTestFlags)
bool FSLSkill11SideOffset::RunTest(const FString& Parameters)
{
	const UClass* Skill11 = LoadClass<USLSkillAbility>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_Skill11.GA_Boss_Skill11_C"));
	if (!TestNotNull(TEXT("Skill 11"), Skill11)) return false;
	const TArray<FSLAttackStep>& Steps = Skill11->GetDefaultObject<USLSkillAbility>()->GetSteps();
	if (!TestFalse(TEXT("adım var"), Steps.IsEmpty())) return false;
	// Kılıç boss'un sağ yanından geçiyor: hedef oraya gelsin
	TestTrue(TEXT("hedef kılıcın yolunda (sağda)"), Steps[0].WarpSideOffset > 0.f);

	// "Facing" modunda motion warping verilen yönü yok sayar, boss hep hedefe döner ve yan kaydırma işe yaramaz
	const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_Skill11.AM_Boss_Skill11"));
	if (!TestNotNull(TEXT("Skill 11 montajı"), Montage)) return false;
	for (const FAnimNotifyEvent& Notify : Montage->Notifies)
	{
		const UAnimNotifyState_MotionWarping* Warp = Cast<UAnimNotifyState_MotionWarping>(Notify.NotifyStateClass);
		const URootMotionModifier_Warp* Modifier = Warp ? Cast<URootMotionModifier_Warp>(Warp->RootMotionModifier) : nullptr;
		if (Modifier)
		{
			TestTrue(TEXT("warp verilen yönü kullanır"), Modifier->RotationType == EMotionWarpRotationType::Default);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLTraceExtraRadius, "SoulsLike.Combat.Trace.ExtraRadiusWidensSweep",
	SLBoothFeedbackTestHelpers::BoothTestFlags)
bool FSLTraceExtraRadius::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("ek yok"), USLCombatComponent::EffectiveTraceRadius(8.f, 0.f), 8.f);
	TestEqual(TEXT("ek eklenir"), USLCombatComponent::EffectiveTraceRadius(8.f, 22.f), 30.f);
	TestEqual(TEXT("eksi ek daraltmaz"), USLCombatComponent::EffectiveTraceRadius(8.f, -5.f), 8.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSkill11WideThrust, "SoulsLike.Gallery.Skill11ThrustHasWideTrace",
	SLBoothFeedbackTestHelpers::BoothTestFlags)
bool FSLSkill11WideThrust::RunTest(const FString& Parameters)
{
	// Saplama ince bir çizgi: 8 cm'lik iz hedefin 10-20 cm yanından geçip ıskalıyordu
	const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_Skill11.AM_Boss_Skill11"));
	if (!TestNotNull(TEXT("Skill 11 montajı"), Montage)) return false;
	float Extra = -1.f;
	for (const FAnimNotifyEvent& Notify : Montage->Notifies)
	{
		if (const USLAnimNotifyState_WeaponTrace* Trace = Cast<USLAnimNotifyState_WeaponTrace>(Notify.NotifyStateClass))
		{
			Extra = FMath::Max(Extra, Trace->GetExtraTraceRadius());
		}
	}
	TestTrue(*FString::Printf(TEXT("iz genişletilmiş (ek %.0f)"), Extra), Extra >= 20.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSkill6Reaches, "SoulsLike.Gallery.Skill6SlashesHaveWideTrace",
	SLBoothFeedbackTestHelpers::BoothTestFlags)
bool FSLSkill6Reaches::RunTest(const FString& Parameters)
{
	// Kesikler hedefin 6-7 cm yanından geçiyordu: iz biraz kalın
	const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_Skill6.AM_Boss_Skill6"));
	if (!TestNotNull(TEXT("Skill 6 montajı"), Montage)) return false;
	int32 Windows = 0;
	for (const FAnimNotifyEvent& Notify : Montage->Notifies)
	{
		if (const USLAnimNotifyState_WeaponTrace* Trace = Cast<USLAnimNotifyState_WeaponTrace>(Notify.NotifyStateClass))
		{
			++Windows;
			TestTrue(*FString::Printf(TEXT("pencere %d iz eki %.0f"), Windows, Trace->GetExtraTraceRadius()), Trace->GetExtraTraceRadius() >= 15.f);
		}
	}
	TestEqual(TEXT("iki kesik penceresi"), Windows, 2);
	return true;
}

namespace SLBoothFeedbackTestHelpers
{
	// Yer değiştiren warp pencereleri (hamle yerinde oynuyor, ilerlemeyi warp ekliyor) ve son kesiğin başı.
	// İlerleme her kesişten önce parçalara bölünür (kesişin ortasında hâlâ yolda olmasın): DashStart ilk parçanın
	// başı, DashEnd son kesikten önce biten en son parçanın sonu (son kesiğin kendi penceresi sayılmaz).
	void FindAdvanceAndLastSwing(const UAnimMontage* Montage, float& OutDashStart, float& OutDashEnd, float& OutLastSwing)
	{
		constexpr float Slack = 0.01f;
		OutDashStart = OutDashEnd = -1.f;
		OutLastSwing = -1.f;
		for (const FAnimNotifyEvent& Notify : Montage->Notifies)
		{
			if (Cast<USLAnimNotifyState_WeaponTrace>(Notify.NotifyStateClass))
			{
				OutLastSwing = FMath::Max(OutLastSwing, Notify.GetTriggerTime());
			}
		}
		for (const FAnimNotifyEvent& Notify : Montage->Notifies)
		{
			const UAnimNotifyState_MotionWarping* Warp = Cast<UAnimNotifyState_MotionWarping>(Notify.NotifyStateClass);
			const URootMotionModifier_Warp* Modifier = Warp ? Cast<URootMotionModifier_Warp>(Warp->RootMotionModifier) : nullptr;
			if (!Modifier || !Modifier->bWarpTranslation || Notify.GetEndTriggerTime() > OutLastSwing + Slack) continue;
			if (OutDashStart < 0.f || Notify.GetTriggerTime() < OutDashStart) OutDashStart = Notify.GetTriggerTime();
			OutDashEnd = FMath::Max(OutDashEnd, Notify.GetEndTriggerTime());
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSkillsCloseDistance, "SoulsLike.Gallery.Skill6And9AdvanceToLastHit",
	SLBoothFeedbackTestHelpers::BoothTestFlags)
bool FSLSkillsCloseDistance::RunTest(const FString& Parameters)
{
	// Skill 6 ve 9 uzaktan başlar, kesikleri savura savura hamle boyunca oyuncuya ilerler ve son (renkli,
	// parry/kaçış) kesikte ona varır. Oyuncu zaten yakındaysa yerinde kalır, bütün kesikler değer
	constexpr float FarStart = 400.f;
	const USLMoveSet* Gallery = LoadObject<USLMoveSet>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/DA_MoveSet_Gallery.DA_MoveSet_Gallery"));
	if (!TestNotNull(TEXT("galeri hamle seti"), Gallery)) return false;

	for (const TCHAR* Skill : {TEXT("Skill6"), TEXT("Skill9")})
	{
		bool bFound = false;
		for (const FSLAttackString& String : Gallery->Strings)
		{
			if (String.Links.IsEmpty() || !GetNameSafe(String.Links[0].Ability).Contains(Skill)) continue;
			bFound = true;
			TestTrue(*FString::Printf(TEXT("%s uzaktan başlar (%.0f >= %.0f)"), *String.Name.ToString(), String.MaxRange, FarStart),
				String.MaxRange >= FarStart);
		}
		TestTrue(*FString::Printf(TEXT("%s bölmesi var"), Skill), bFound);

		const FString Path = FString::Printf(TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_%s.AM_Boss_%s"), Skill, Skill);
		const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, *Path);
		if (!TestNotNull(*Path, Montage)) continue;
		float DashStart, DashEnd, LastSwing;
		SLBoothFeedbackTestHelpers::FindAdvanceAndLastSwing(Montage, DashStart, DashEnd, LastSwing);
		TestTrue(*FString::Printf(TEXT("%s ilerleme penceresi var"), Skill), DashEnd > DashStart && DashStart >= 0.f);
		// Hamlenin başından ilerler (tek atılışta değil)
		TestTrue(*FString::Printf(TEXT("%s baştan ilerler (%.2f)"), Skill, DashStart), DashStart <= 0.15f);
		// Son kesik başlarken oyuncuda: ilerleme ondan önce biter, ama hemen önce
		TestTrue(*FString::Printf(TEXT("%s son kesikten önce varır (%.2f <= %.2f)"), Skill, DashEnd, LastSwing), DashEnd <= LastSwing + 0.01f);
		TestTrue(*FString::Printf(TEXT("%s varış son kesiğe yakın (%.2f)"), Skill, LastSwing - DashEnd), LastSwing - DashEnd <= 0.1f);

		// Son kesikteki adım da hedefe ölçeklensin: Skill 9'un son kesiği 1.3 m ileri adım atıyor,
		// warp'sız oyuncunun dibine girip kılıcı arkasına indiriyordu
		bool bLastSwingWarped = false;
		for (const FAnimNotifyEvent& Notify : Montage->Notifies)
		{
			const UAnimNotifyState_MotionWarping* Warp = Cast<UAnimNotifyState_MotionWarping>(Notify.NotifyStateClass);
			const URootMotionModifier_Warp* Modifier = Warp ? Cast<URootMotionModifier_Warp>(Warp->RootMotionModifier) : nullptr;
			bLastSwingWarped |= Modifier && Modifier->bWarpTranslation
				&& Notify.GetTriggerTime() <= LastSwing && Notify.GetEndTriggerTime() > LastSwing;
		}
		if (FCString::Strcmp(Skill, TEXT("Skill9")) == 0)
		{
			TestTrue(*FString::Printf(TEXT("%s son kesiğin adımı hedefe göre"), Skill), bLastSwingWarped);
		}
	}
	return true;
}

#endif
