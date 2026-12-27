// Uçan kılıç / havadan iniş cilası: çağırırken kırmızı kılıç, tepede mavi parlama,
// kılıçlara karşı block (darbe tepkisinde bile), geri itme ve iki block darbe animasyonu.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Abilities/SLAirSlamAbility.h"
#include "Abilities/SLBlockAbility.h"
#include "Abilities/SLFlyingSwordsAbility.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Characters/SLEnemyCharacter.h"
#include "Abilities/SLAttributeSet.h"
#include "Combat/SLFlyingSword.h"
#include "Combat/SLCombatComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Materials/MaterialInterface.h"
#include "SLGameplayTags.h"
#include "SLTestWorld.h"

namespace SLSkillPolishTestHelpers
{
	constexpr EAutomationTestFlags PolishTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	ASLEnemyCharacter* SpawnPolishBoss(UWorld* World, const FVector& Location = FVector(0, 0, 100),
		const FRotator& Rotation = FRotator::ZeroRotator)
	{
		UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
			TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASLEnemyCharacter* Boss = BossClass ? World->SpawnActor<ASLEnemyCharacter>(BossClass, Location, Rotation, Params) : nullptr;
		if (Boss) UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss)->InitAbilityActorInfo(Boss, Boss);
		return Boss;
	}

	bool SetPolishTestStep(UObject* Ability, UAnimMontage* Montage)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLSummonRedWeapon, "SoulsLike.Boss.FlyingSwords.WeaponGlowsWhileSummoning",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLSummonRedWeapon::RunTest(const FString& Parameters)
{
	UClass* AbilityClass = LoadClass<USLFlyingSwordsAbility>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_FlyingSwords.GA_Boss_FlyingSwords_C"));
	if (!TestNotNull(TEXT("uçan kılıç yeteneği"), AbilityClass)) return false;
	const USLFlyingSwordsAbility* Defaults = AbilityClass->GetDefaultObject<USLFlyingSwordsAbility>();
	const ASLFlyingSword* SwordDefaults = Defaults->GetSwordClass() ? Defaults->GetSwordClass()->GetDefaultObject<ASLFlyingSword>() : nullptr;
	const UMaterialInterface* Glow = SwordDefaults ? SwordDefaults->GlowMaterial.Get() : nullptr;
	if (!TestNotNull(TEXT("kılıç parlaması"), Glow)) return false;

	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SLSkillPolishTestHelpers::SpawnPolishBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss) || !TestNotNull(TEXT("boss kılıcı"), Boss->GetWeaponMesh())) return false;
	Boss->GetMesh()->InitAnim(true);
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	const UMaterialInterface* Before = Boss->GetWeaponMesh()->GetOverlayMaterial();

	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(AbilityClass));
	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));
	World.Advance(0.1f);
	TestTrue(TEXT("çağırırken kılıcı kırmızı"), Boss->GetWeaponMesh()->GetOverlayMaterial() == Glow);

	// Son kılıç atıldı (0,6 + 4 x 0,35 = 2,0 sn) ve yetenek bitti: havadan iniş yere değene kadar kırmızı kalır
	World.Advance(2.5f);
	TestTrue(TEXT("atış bitse de kırmızı"), Boss->GetWeaponMesh()->GetOverlayMaterial() == Glow);
	TestTrue(TEXT("öncesi farklı"), Boss->GetWeaponMesh()->GetOverlayMaterial() != Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRedWeaponEndsOnLanding, "SoulsLike.Boss.AirSlam.LandingEndsRedWeapon",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLRedWeaponEndsOnLanding::RunTest(const FString& Parameters)
{
	const UClass* SwordsClass = LoadClass<USLFlyingSwordsAbility>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_FlyingSwords.GA_Boss_FlyingSwords_C"));
	const TSubclassOf<ASLFlyingSword> SwordClass = SwordsClass ? SwordsClass->GetDefaultObject<USLFlyingSwordsAbility>()->GetSwordClass() : nullptr;
	UMaterialInterface* Glow = SwordClass ? SwordClass->GetDefaultObject<ASLFlyingSword>()->GlowMaterial.Get() : nullptr;
	UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_AirSlam.AM_Boss_AirSlam"));
	if (!TestNotNull(TEXT("parlama"), Glow) || !TestNotNull(TEXT("iniş montajı"), Montage)) return false;

	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SLSkillPolishTestHelpers::SpawnPolishBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	Boss->GetMesh()->InitAnim(true);
	USLCombatComponent* Combat = Boss->FindComponentByClass<USLCombatComponent>();
	if (!TestNotNull(TEXT("savaş bileşeni"), Combat)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);

	// Uçan kılıçlar kılıcı kırmızı bıraktı; havadan iniş yere değince eski haline döner
	Combat->SetWeaponGlow(Glow, 10.f);
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLAirSlamAbility::StaticClass()));
	const FGameplayAbilitySpec* Given = ASC->FindAbilitySpecFromHandle(Handle);
	if (!TestTrue(TEXT("adım"), Given && SLSkillPolishTestHelpers::SetPolishTestStep(Given->GetPrimaryInstance(), Montage))) return false;
	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));
	TestTrue(TEXT("havadayken kırmızı"), Boss->GetWeaponMesh()->GetOverlayMaterial() == Glow);
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Boss, SLGameplayTags::Event_AirSlam_Land, FGameplayEventData());
	TestFalse(TEXT("inince eski hali"), Combat->IsWeaponGlowing());
	ASC->CancelAbilityHandle(Handle);

	// İniş hiç gelmezse (seri bozuldu) kılıç sonsuza dek kırmızı kalmaz
	Combat->SetWeaponGlow(Glow, 1.f);
	World.Advance(1.2f);
	TestFalse(TEXT("süre dolunca eski hali"), Combat->IsWeaponGlowing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLAirSlamApexFlash, "SoulsLike.Boss.AirSlam.FlashAtApex",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLAirSlamApexFlash::RunTest(const FString& Parameters)
{
	UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_AirSlam.AM_Boss_AirSlam"));
	if (!TestNotNull(TEXT("iniş montajı"), Montage)) return false;

	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SLSkillPolishTestHelpers::SpawnPolishBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	Boss->GetMesh()->InitAnim(true);
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLAirSlamAbility::StaticClass()));
	const FGameplayAbilitySpec* Given = ASC->FindAbilitySpecFromHandle(Handle);
	if (!TestTrue(TEXT("adım"), Given && SLSkillPolishTestHelpers::SetPolishTestStep(Given->GetPrimaryInstance(), Montage))) return false;
	// Parlama yalnızca renkli saldırıda (uçan kılıçlarla gelen iniş mavidir)
	Cast<USLMeleeAttackAbility>(Given->GetPrimaryInstance())->SetColorOverride(ESLAttackColor::Blue);

	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));
	World.Advance(0.3f);
	// Mavi parlama (gövde kenar ışığı) yükselirken değil...
	TestNull(TEXT("yükselirken parlama yok"), Boss->GetMesh()->GetOverlayMaterial());
	// ...en tepeye varınca (1,53 sn)
	World.Advance(1.3f);
	TestNotNull(TEXT("tepede mavi parlama"), Boss->GetMesh()->GetOverlayMaterial());
	ASC->CancelAbilityHandle(Handle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockDuringHitReact, "SoulsLike.Combat.Block.StartsDuringHitReact",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLBlockDuringHitReact::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	ASLEnemyCharacter* Character = SLSkillPolishTestHelpers::SpawnPolishBoss(World.Get());
	if (!TestNotNull(TEXT("karakter"), Character)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);

	const FGameplayAbilitySpecHandle Block = ASC->GiveAbility(FGameplayAbilitySpec(USLBlockAbility::StaticClass()));
	const FGameplayAbilitySpecHandle Slam = ASC->GiveAbility(FGameplayAbilitySpec(USLAirSlamAbility::StaticClass()));

	// Bir kılıç çarptı (darbe tepkisi): saldıramaz ama block'a geçebilir
	ASC->SetLooseGameplayTagCount(SLGameplayTags::State_HitReact, 1);
	TestFalse(TEXT("darbe tepkisinde saldırı yok"), ASC->TryActivateAbility(Slam));
	TestTrue(TEXT("darbe tepkisinde block var"), ASC->TryActivateAbility(Block));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockedSwordPushes, "SoulsLike.Boss.FlyingSwords.BlockedSwordPushesBack",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLBlockedSwordPushes::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	// Savunan oyuncu: +X'e bakıyor, kılıç önünden (+X tarafından) geliyor
	UClass* PlayerClass = LoadClass<ASLCharacterBase>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASLCharacterBase* Defender = PlayerClass ? World.Get()->SpawnActor<ASLCharacterBase>(PlayerClass, FVector(0, 0, 100),
		FRotator::ZeroRotator, Params) : nullptr;
	if (!TestNotNull(TEXT("savunan"), Defender)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Defender);
	ASC->InitAbilityActorInfo(Defender, Defender);
	ASC->SetLooseGameplayTagCount(SLGameplayTags::State_Blocking, 1);
	// Block kaynağı dolu (boşsa sonuç "gard kırıldı" olur)
	for (const FGameplayAttribute& Attribute : { USLAttributeSet::GetMaxFocusAttribute(), USLAttributeSet::GetFocusAttribute(),
		USLAttributeSet::GetMaxGuardAttribute(), USLAttributeSet::GetGuardAttribute() })
	{
		ASC->SetNumericAttributeBase(Attribute, 1000.f);
	}

	ASLFlyingSword* Sword = World.Get()->SpawnActor<ASLFlyingSword>(FVector(300, 0, 100), FRotator(0, 180, 0));
	if (!TestNotNull(TEXT("kılıç"), Sword)) return false;
	Sword->Init(nullptr, nullptr, FVector::ZeroVector, FVector(0, 100, 0), 10.f, nullptr);

	FHitResult Hit;
	Hit.ImpactPoint = Defender->GetActorLocation() + FVector(40, 0, 0);
	Hit.ImpactNormal = FVector(1, 0, 0);
	Sword->Strike(Defender, Hit);

	// Normal block gibi: savunan kılıcın geldiği yönde geri kayar
	const TSharedPtr<FRootMotionSource> Push = Defender->GetCharacterMovement()->GetRootMotionSource(TEXT("SLPushback"));
	if (!TestTrue(TEXT("block'lanan kılıç geri iter"), Push.IsValid())) return false;
	// Parry animasyonu yerinde durur: geri gidiş hissedilsin diye her kılıç belirgin iter
	const FRootMotionSource_ConstantForce* Force = static_cast<const FRootMotionSource_ConstantForce*>(Push.Get());
	const float Distance = Force->Force.Size() * Force->Duration;
	TestTrue(*FString::Printf(TEXT("belirgin geri itiş (%.0f cm)"), Distance), Distance >= 80.f);
	TestTrue(TEXT("geriye doğru"), Force->Force.X < 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockHitAlternates, "SoulsLike.Combat.Block.HitAnimationsAlternate",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLBlockHitAlternates::RunTest(const FString& Parameters)
{
	const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr,
		TEXT("/Game/SoulsLike/Animations/Player/AM_2H_Block.AM_2H_Block"));
	if (!TestNotNull(TEXT("block montajı"), Montage)) return false;

	// İki darbe bölümü de block duruşuna döner (biri bitince block sürer)
	for (const FName Section : { FName("Hit"), FName("Hit2") })
	{
		const int32 Index = Montage->GetSectionIndex(Section);
		if (!TestTrue(*FString::Printf(TEXT("%s bölümü var"), *Section.ToString()), Index != INDEX_NONE)) continue;
		TestEqual(*FString::Printf(TEXT("%s sonrası block duruşu"), *Section.ToString()),
			Montage->GetAnimCompositeSection(Index).NextSectionName, FName("Loop"));
	}

	// Block montajı (üst gövde) kök hareketsiz olmalı: tek bir kök hareketli parça bile tüm block boyunca
	// yürümeyi kilitler ve kılıçların geri itişini ezer. Ağır darbe tepkisi ayrı montajda (HeavyBlockMontage).
	TestFalse(TEXT("block sırasında yürünebilir"), Montage->HasRootMotion());
	TestFalse(TEXT("ağır darbe block montajında değil"), Montage->IsValidSectionName(FName("Hit3")));

	// Her darbede öbür animasyon: bi öyle bi böyle
	const FName Hit("Hit"), Hit2("Hit2"), Parry("Parry"), Parry2("Parry2");
	TestEqual(TEXT("1. darbe"), USLBlockAbility::PickAlternatingSection(0, Montage, Hit, Hit2), Hit);
	TestEqual(TEXT("2. darbe"), USLBlockAbility::PickAlternatingSection(1, Montage, Hit, Hit2), Hit2);
	TestEqual(TEXT("3. darbe"), USLBlockAbility::PickAlternatingSection(2, Montage, Hit, Hit2), Hit);
	// İkinci bölümü olmayan montaj hep aynısını oynar
	TestEqual(TEXT("tek darbe animasyonu"), USLBlockAbility::PickAlternatingSection(1, nullptr, Hit, Hit2), Hit);

	// Uçan kılıçlar savuşturma animasyonuyla karşılanır: Parry, Parry2, Parry...
	const int32 Parry2Index = Montage->GetSectionIndex(Parry2);
	if (TestTrue(TEXT("Parry2 bölümü var"), Parry2Index != INDEX_NONE))
	{
		TestEqual(TEXT("Parry2 sonrası block duruşu"), Montage->GetAnimCompositeSection(Parry2Index).NextSectionName, FName("Loop"));
	}
	TestEqual(TEXT("1. kılıç"), USLBlockAbility::PickAlternatingSection(0, Montage, Parry, Parry2), Parry);
	TestEqual(TEXT("2. kılıç"), USLBlockAbility::PickAlternatingSection(1, Montage, Parry, Parry2), Parry2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockDeflectsThrown, "SoulsLike.Combat.Block.ThrownWeaponsAreDeflected",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLBlockDeflectsThrown::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	const ASLFlyingSword* Sword = World.Get()->SpawnActor<ASLFlyingSword>();
	const ASLEnemyCharacter* Boss = SLSkillPolishTestHelpers::SpawnPolishBoss(World.Get());
	// Fırlatılan silah (karakter değil) savuşturulur; kılıçla vuran karakter normal block'lanır
	TestTrue(TEXT("uçan kılıç savuşturulur"), USLBlockAbility::IsDeflection(Sword));
	TestFalse(TEXT("kılıç darbesi block'lanır"), USLBlockAbility::IsDeflection(Boss));
	TestFalse(TEXT("bilinmeyen"), USLBlockAbility::IsDeflection(nullptr));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBlockCrushingBlow, "SoulsLike.Combat.Block.CrushingBlowKnocksBack",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLBlockCrushingBlow::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	const ASLEnemyCharacter* Boss = SLSkillPolishTestHelpers::SpawnPolishBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);

	// Ezici darbe (havadan iniş) block'lanınca ağır darbe animasyonu: Hit3
	TestFalse(TEXT("normal darbe"), USLBlockAbility::IsCrushingBlow(Boss));
	ASC->AddLooseGameplayTag(SLGameplayTags::State_Attack_Crushing);
	TestTrue(TEXT("ezici darbe"), USLBlockAbility::IsCrushingBlow(Boss));
	ASC->RemoveLooseGameplayTag(SLGameplayTags::State_Attack_Crushing);
	TestFalse(TEXT("bilinmeyen"), USLBlockAbility::IsCrushingBlow(nullptr));

	return true;
}

namespace SLSkillPolishTestHelpers
{
	TSubclassOf<USLBlockAbility> FindPlayerBlockClass(const UClass* PlayerClass)
	{
		const ASLCharacterBase* Player = PlayerClass ? PlayerClass->GetDefaultObject<ASLCharacterBase>() : nullptr;
		if (!Player) return nullptr;
		for (const TSubclassOf<UGameplayAbility>& Ability : Player->GetStartupAbilities())
		{
			if (Ability && Ability->IsChildOf<USLBlockAbility>()) return Ability.Get();
		}
		return nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHeavyBlockFullBody, "SoulsLike.Combat.Block.HeavyBlockIsFullBody",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLHeavyBlockFullBody::RunTest(const FString& Parameters)
{
	// Ezici darbe tepkisi tüm vücutla oynar (block montajı yalnızca üst gövde): bacaklar da sarsılır,
	// animasyonun kendi hareketiyle geriye gider
	const UClass* PlayerClass = LoadClass<ASLCharacterBase>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	const TSubclassOf<USLBlockAbility> BlockClass = SLSkillPolishTestHelpers::FindPlayerBlockClass(PlayerClass);
	if (!TestNotNull(TEXT("oyuncunun block yeteneği"), BlockClass.Get())) return false;
	const UAnimMontage* Heavy = BlockClass->GetDefaultObject<USLBlockAbility>()->GetHeavyBlockMontage();
	if (!TestNotNull(TEXT("ağır block montajı"), Heavy)) return false;
	TestEqual(TEXT("tüm vücut slotu"), Heavy->SlotAnimTracks[0].SlotName, FName("DefaultSlot"));
	const FAnimSegment* Segment = Heavy->SlotAnimTracks[0].AnimTrack.GetSegmentAtTime(0.01f);
	const UAnimSequence* Anim = Segment ? Cast<UAnimSequence>(Segment->GetAnimReference()) : nullptr;
	if (TestNotNull(TEXT("Hit3 animasyonu"), Anim))
	{
		TestEqual(TEXT("Block Hit 3"), Anim->GetName(), FString(TEXT("AS_2Hand_Base_Block_Hit_3")));
		TestTrue(TEXT("kök hareketi açık"), Anim->bEnableRootMotion);
	}
	TestTrue(TEXT("geriye taşır"), Heavy->HasRootMotion());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLHeavyBlockPlays, "SoulsLike.Combat.Block.CrushingBlowPlaysFullBodyRecoil",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLHeavyBlockPlays::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	UClass* PlayerClass = LoadClass<ASLCharacterBase>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	const TSubclassOf<USLBlockAbility> BlockClass = SLSkillPolishTestHelpers::FindPlayerBlockClass(PlayerClass);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASLCharacterBase* Player = PlayerClass ? World.Get()->SpawnActor<ASLCharacterBase>(PlayerClass, FVector(0, 0, 100),
		FRotator::ZeroRotator, Params) : nullptr;
	ASLEnemyCharacter* Boss = SLSkillPolishTestHelpers::SpawnPolishBoss(World.Get(), FVector(200, 0, 100));
	if (!TestNotNull(TEXT("oyuncu"), Player) || !TestNotNull(TEXT("boss"), Boss) || !TestNotNull(TEXT("block"), BlockClass.Get())) return false;
	Player->GetMesh()->InitAnim(true);
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player);
	ASC->InitAbilityActorInfo(Player, Player);
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(BlockClass));
	if (!TestTrue(TEXT("block başladı"), ASC->TryActivateAbility(Handle))) return false;

	UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss)->AddLooseGameplayTag(SLGameplayTags::State_Attack_Crushing);
	FGameplayEventData Payload;
	Payload.Instigator = Boss;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Player, SLGameplayTags::Event_Blocked, Payload);

	const UAnimMontage* Heavy = BlockClass->GetDefaultObject<USLBlockAbility>()->GetHeavyBlockMontage();
	UAnimInstance* Anim = Player->GetMesh()->GetAnimInstance();
	TestTrue(TEXT("tüm vücut geri savrulma oynuyor"), Heavy && Anim && Anim->Montage_IsPlaying(Heavy));
	const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle);
	TestTrue(TEXT("block sürüyor"), Spec && Spec->IsActive());

	// Savrulurken tuş bırakılsa da animasyon yarıda kesilmez
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Player, SLGameplayTags::Event_Input_BlockReleased, FGameplayEventData());
	TestTrue(TEXT("savrulma sürüyor"), Heavy && Anim && Anim->Montage_IsPlaying(Heavy));
	ASC->CancelAbilityHandle(Handle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLAirSlamCrushingBlast, "SoulsLike.Boss.AirSlam.CrushingBlowWithBlast",
	SLSkillPolishTestHelpers::PolishTestFlags)
bool FSLAirSlamCrushingBlast::RunTest(const FString& Parameters)
{
	UClass* SlamClass = LoadClass<USLAirSlamAbility>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_AirSlam.GA_Boss_AirSlam_C"));
	UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/SoulsLike/Enemies/Boss/AM_Boss_AirSlam.AM_Boss_AirSlam"));
	if (!TestNotNull(TEXT("havadan iniş"), SlamClass) || !TestNotNull(TEXT("iniş montajı"), Montage)) return false;

	// İnip vurduğu an patlama efekti
	const FSoftObjectProperty* BlastProp = FindFProperty<FSoftObjectProperty>(SlamClass, TEXT("LandingBlast"));
	if (TestNotNull(TEXT("patlama alanı"), BlastProp))
	{
		const FSoftObjectPtr& Blast = *BlastProp->ContainerPtrToValuePtr<FSoftObjectPtr>(SlamClass->GetDefaultObject());
		TestFalse(TEXT("patlama efekti seçili"), Blast.IsNull());
	}

	// İniş boyunca darbe ezicidir; bitince değil
	FSLTestWorld World;
	ASLEnemyCharacter* Boss = SLSkillPolishTestHelpers::SpawnPolishBoss(World.Get());
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	Boss->GetMesh()->InitAnim(true);
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
	const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(FGameplayAbilitySpec(USLAirSlamAbility::StaticClass()));
	const FGameplayAbilitySpec* Given = ASC->FindAbilitySpecFromHandle(Handle);
	if (!TestTrue(TEXT("adım"), Given && SLSkillPolishTestHelpers::SetPolishTestStep(Given->GetPrimaryInstance(), Montage))) return false;
	TestTrue(TEXT("yetenek başladı"), ASC->TryActivateAbility(Handle));
	TestTrue(TEXT("iniş ezici"), USLBlockAbility::IsCrushingBlow(Boss));
	ASC->CancelAbilityHandle(Handle);
	TestFalse(TEXT("bitince normal"), USLBlockAbility::IsCrushingBlow(Boss));
	return true;
}

#endif
