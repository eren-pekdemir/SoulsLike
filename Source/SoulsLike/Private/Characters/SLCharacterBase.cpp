// Fill out your copyright notice in the Description page of Project Settings.


#include "Public/Characters/SLCharacterBase.h"

#include "AbilitySystemComponent.h"
#include "Core/SLGameMode.h"
#include "Abilities/GameplayAbility.h"
#include "Abilities/SLAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameplayEffect.h"
#include "SLGameplayTags.h"
#include "GameFramework/RootMotionSource.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Combat/SLCombatTypes.h"
#include "Combat/SLHitDirection.h"
#include "MotionWarpingComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"


// Sets default values
ASLCharacterBase::ASLCharacterBase()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Weapon"));
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetupAttachment(GetMesh(), TEXT("WeaponSocket_R"));
	
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	Attributes = CreateDefaultSubobject<USLAttributeSet>(TEXT("Attributes"));
	
	Combat = CreateDefaultSubobject<USLCombatComponent>(TEXT("Combat"));

	MotionWarping = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));
}

void ASLCharacterBase::HandleDamage(float Damage, AActor* DamageInstigator)
{
	GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, FString::Printf(TEXT("%s -%.0f (kalan %.0f)"), *GetName(), Damage, Attributes->GetHealth()));
	
	if (Attributes->GetHealth() <= 0.0f)
	{
		if (!IsDead()) Die(DamageInstigator);
		return;   // ölen karaktere sarsılma event'i gitmesin
	}

	Combat->PlayVoice(ESLVoice::Pain);

	// Sendeleyen ya da yerde yatan karakter zaten savunmasız: küçük sarsılma onu kesmesin
	FGameplayTagContainer NoReactTags;
	NoReactTags.AddTag(SLGameplayTags::State_Staggered);
	NoReactTags.AddTag(SLGameplayTags::State_Down);
	if (AbilitySystem->HasAnyMatchingGameplayTags(NoReactTags) || HasHyperArmor()) return;

	// GA_HitReact bu event'le kendiliğinden başlar (yeteneğin trigger'ı)
	FGameplayEventData Payload;
	Payload.Instigator = DamageInstigator;
	Payload.EventMagnitude = Damage;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(this, SLGameplayTags::Event_HitReact, Payload);
}

bool ASLCharacterBase::IsDead() const
{
	return GetAbilitySystemComponent()->HasMatchingGameplayTag(SLGameplayTags::State_Dead);
}

void ASLCharacterBase::ApplyHitStop(float Duration)
{
	if (Duration <= 0.f) return;

	// Yalnızca bu karakteri yavaşlatır; timer dünya zamanında çalıştığı için süre kaymaz.
	CustomTimeDilation = 0.02f;
	GetWorldTimerManager().SetTimer(HitStopTimer,
		FTimerDelegate::CreateWeakLambda(this, [this]() { CustomTimeDilation = 1.f; }),
		Duration, false);
}

ESLHitResult ASLCharacterBase::ResolveHit(AActor* Attacker, ESLAttackType Type, bool bUnblockable)
{
	// Sendeleyene ağır vuruş: yere düşer. Hasar yine normal uygulanır.
	if (Type == ESLAttackType::Heavy && AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Staggered))
	{
		EndStaggerWindow();   // yerde yatma kendi State.Down'ını verir
		SendEventToSelf(SLGameplayTags::Event_Knockdown, Attacker);
		return ESLHitResult::Knockdown;
	}

	// Bloklanamaz saldırı (kırmızı): ne parry ne blok, düz isabet
	if (bUnblockable) return ESLHitResult::Hit;

	// Parry: ağır saldırı savuşturulamaz. Oyuncu blok tuşuna doğru anda basar (State.Parrying),
	// düşman bloklarken ParryChance ile savuşturur.
	if (Type != ESLAttackType::Heavy && SLCombat::GetHitDirection(this, Attacker) == ESLHitDirection::Front)
	{
		const bool bTimedParry = AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Parrying);
		const bool bChanceParry = ParryChance > 0.f && IsBlockingAgainst(Attacker) && FMath::FRand() < ParryChance;
		if (bTimedParry || bChanceParry)
		{
			SendEventToSelf(SLGameplayTags::Event_ParrySuccess, Attacker);
			if (ASLCharacterBase* AttackerChar = Cast<ASLCharacterBase>(Attacker))
			{
				AttackerChar->ReceiveParried(this);
			}
			return ESLHitResult::Parried;
		}
	}

	if (!IsBlockingAgainst(Attacker)) return ESLHitResult::Hit;
	
	const float Remaining = SpendBlockResource(Type);
	if (Remaining <= 0.f)
	{
		BreakGuard(Attacker);
		return ESLHitResult::GuardBroken;
	}

	SendEventToSelf(SLGameplayTags::Event_Blocked, Attacker);
	return ESLHitResult::Blocked;
}

float ASLCharacterBase::GetMaxHealth() const
{
	return Attributes ? Attributes->GetMaxHealth() : 0.f;
}

void ASLCharacterBase::ApplyDirectDamage(float Damage, AActor* DamageInstigator)
{
	if (Damage <= 0.f || IsDead()) return;
	const float Health = AbilitySystem->GetNumericAttribute(USLAttributeSet::GetHealthAttribute());
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetHealthAttribute(), FMath::Max(Health - Damage, 0.f));
	HandleDamage(Damage, DamageInstigator);
}

bool ASLCharacterBase::ReceiveParried(AActor* Parrier)
{
	if (IsDead()) return false;

	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	if (Parrier) ApplyPushback(Parrier->GetActorLocation(), Feel->ParryRecoilPush);

	// Oyuncu savuşturuldu: kısa sendeleme (kendi StaggerDuration'ı)
	if (!bUseGuardBar)
	{
		BeginStaggerWindow();
		SendEventToSelf(SLGameplayTags::Event_Stagger, Parrier);
		return false;
	}

	// Düşman: saldırısı kesilir, gardı (Sha-Chi) erir
	const FGameplayTagContainer AttackTags(SLGameplayTags::Ability_Attack);
	AbilitySystem->CancelAbilities(&AttackTags);
	AbilitySystem->ApplyModToAttribute(USLAttributeSet::GetGuardAttribute(), EGameplayModOp::Additive, -Feel->ParryGuardDamage);
	LastGuardHitTime = GetWorld()->GetTimeSeconds();

	if (Attributes->GetGuard() <= 0.f)
	{
		BreakGuard(Parrier);
		return true;
	}

	// Kısa geri sekme: vurulma tepkisi (yönü savuşturana göre)
	SendEventToSelf(SLGameplayTags::Event_HitReact, Parrier);
	return false;
}

void ASLCharacterBase::MarkFocusSpent()
{
	LastFocusSpendTime = GetWorld()->GetTimeSeconds();
}

void ASLCharacterBase::BreakGuard(AActor* Attacker)
{
	// Denge hemen dolar, sendeleme süresi zaten koruma sağlar
	if (bUseGuardBar)
	{
		AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), Attributes->GetMaxGuard());
	}
	BeginStaggerWindow();
	SendEventToSelf(SLGameplayTags::Event_Stagger, Attacker);
}

void ASLCharacterBase::ApplyPushback(const FVector& FromLocation, float Distance)
{
	if (Distance <= 0.f || IsDead()) return;

	FVector Dir = GetActorLocation() - FromLocation;
	Dir.Z = 0.f;
	if (!Dir.Normalize()) Dir = -GetActorForwardVector();

	const float Duration = GetDefault<USLCombatFeelSettings>()->PushDuration;
	TSharedPtr<FRootMotionSource_ConstantForce> Push = MakeShared<FRootMotionSource_ConstantForce>();
	Push->InstanceName = TEXT("SLPushback");
	Push->AccumulateMode = ERootMotionAccumulateMode::Additive;   // saldırı montajının kök hareketiyle toplanır
	Push->Priority = 5;
	Push->Force = Dir * (Distance / Duration);
	Push->Duration = Duration;
	Push->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	Push->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
	GetCharacterMovement()->ApplyRootMotionSource(Push);
}

void ASLCharacterBase::BeginStaggerWindow()
{
	// Sayaç değil sabit 1: pencere tekrar açılırsa süre baştan başlar, tag birikmez
	AbilitySystem->SetLooseGameplayTagCount(SLGameplayTags::State_Staggered, 1);
	GetWorldTimerManager().SetTimer(StaggerTimer, this, &ASLCharacterBase::EndStaggerWindow, StaggerDuration, false);
}

void ASLCharacterBase::EndStaggerWindow()
{
	GetWorldTimerManager().ClearTimer(StaggerTimer);
	AbilitySystem->SetLooseGameplayTagCount(SLGameplayTags::State_Staggered, 0);
}

float ASLCharacterBase::SpendBlockResource(ESLAttackType Type)
{
	const bool bHeavy = (Type == ESLAttackType::Heavy);

	if (bUseGuardBar)
	{
		const float GuardDamage = bHeavy ? GuardDamageHeavy : GuardDamageLight;
		AbilitySystem->ApplyModToAttribute(USLAttributeSet::GetGuardAttribute(), EGameplayModOp::Additive, -GuardDamage);
		LastGuardHitTime = GetWorld()->GetTimeSeconds();   // vurulduğu sürece denge dolmasın
		return Attributes->GetGuard();
	}

	if (bBlockUsesFocus)
	{
		const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
		const float Cost = bHeavy ? Feel->BlockFocusCostHeavy : Feel->BlockFocusCostLight;
		AbilitySystem->ApplyModToAttribute(USLAttributeSet::GetFocusAttribute(), EGameplayModOp::Additive, -Cost);
		MarkFocusSpent();
		return Attributes->GetFocus();
	}

	const float Cost = bHeavy ? BlockCostHeavy : BlockCostLight;
	AbilitySystem->ApplyModToAttribute(USLAttributeSet::GetStaminaAttribute(), EGameplayModOp::Additive, -Cost);
	return Attributes->GetStamina();
}

void ASLCharacterBase::SendEventToSelf(FGameplayTag EventTag, AActor* EventInstigator)
{
	// Instigator, tepki montajının yönünü seçmek için gerekli
	FGameplayEventData Payload;
	Payload.Instigator = EventInstigator;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(this, EventTag, Payload);
}

void ASLCharacterBase::ApplyEffectToSelf(TSubclassOf<UGameplayEffect> EffectClass)
{
	if (!EffectClass) return;

	const FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(EffectClass, 1.f, AbilitySystem->MakeEffectContext());
	if (Spec.IsValid())
	{
		AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	}
}

// Called when the game starts or when spawned
void ASLCharacterBase::BeginPlay()
{
	Super::BeginPlay();
	
	AbilitySystem->InitAbilityActorInfo(this, this);

	LinkMeshParts();

	// Can, karakter başına Blueprint'ten (önce üst sınır, sonra değer: clamp'e takılmasın)
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetMaxHealthAttribute(), StartingHealth);
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetHealthAttribute(), StartingHealth);

	for (auto AbilityClass : StartupAbilities)
	{
		AbilitySystem->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1));
	}
	
	for (const TSubclassOf<UGameplayEffect>& EffectClass : StartupEffects)
	{
		ApplyEffectToSelf(EffectClass);
	}

	if (bUseGuardBar)
	{
		GetWorldTimerManager().SetTimer(GuardRegenTimer, this, &ASLCharacterBase::TickGuardRegen,
			GuardRegenInterval, true);
	}
}

void ASLCharacterBase::TickGuardRegen()
{
	if (IsDead())
	{
		GetWorldTimerManager().ClearTimer(GuardRegenTimer);
		return;
	}

	if (GetWorld()->GetTimeSeconds() - LastGuardHitTime < GuardRegenDelay) return;
	if (Attributes->GetGuard() >= Attributes->GetMaxGuard()) return;

	// Base değere ekler; PreAttributeBaseChange MaxGuard'a sıkıştırır
	AbilitySystem->ApplyModToAttribute(USLAttributeSet::GetGuardAttribute(), EGameplayModOp::Additive,
		GuardRegenRate * GuardRegenInterval);
}

UAbilitySystemComponent* ASLCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

ESLFinisherPose ASLCharacterBase::GetFinisherPose() const
{
	if (IsDead()) return ESLFinisherPose::None;

	if (AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Down))
	{
		return ESLFinisherPose::Lying;
	}

	return ESLFinisherPose::Standing;
}

bool ASLCharacterBase::IsBlockingAgainst(const AActor* Attacker) const
{
	return AbilitySystem->HasMatchingGameplayTag(SLGameplayTags::State_Blocking)
		&& SLCombat::GetHitDirection(this, Attacker) == ESLHitDirection::Front;
}

void ASLCharacterBase::AddFocus(float Amount)
{
	if (Amount <= 0.f || !IsPlayerControlled() || IsDead()) return;
	const float Current = AbilitySystem->GetNumericAttribute(USLAttributeSet::GetFocusAttribute());
	const float Max = AbilitySystem->GetNumericAttribute(USLAttributeSet::GetMaxFocusAttribute());
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetFocusAttribute(), FMath::Min(Current + Amount, Max));
}

float ASLCharacterBase::GetHealth() const
{
	return Attributes->GetHealth();
}

void ASLCharacterBase::DieByFinisher(AActor* Killer, UAnimMontage* VictimMontage)
{
	if (IsDead()) return;

	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetHealthAttribute(), 0.f);
	Die(Killer, VictimMontage);
}

void ASLCharacterBase::Die(AActor* Killer, UAnimMontage* OverrideMontage)
{
	AbilitySystem->CancelAllAbilities();

	AbilitySystem->AddLooseGameplayTag(SLGameplayTags::State_Dead);
	Combat->PlayVoice(ESLVoice::Death);

	// Oyuncu öldü: karşılaşma baştan başlar
	if (IsPlayerControlled())
	{
		if (ASLGameMode* GameMode = GetWorld()->GetAuthGameMode<ASLGameMode>())
		{
			GameMode->NotifyPlayerDied();
		}
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();

	const ESLHitDirection Direction = SLCombat::GetHitDirection(this, Killer);
	UAnimMontage* DeathMontage = OverrideMontage ? OverrideMontage : SLCombat::PickMontage(Direction,
		DeathFrontMontages, DeathBackMontages, DeathLeftMontages, DeathRightMontages);
	if (DeathMontage)
	{
		PlayAnimMontage(DeathMontage);

		// Montaj biterse (Auto Blend Out açık kalmış ya da bir şey kesmiş) ölü ayağa kalkmasın:
		// bitmeye başladığı anki pozda iskeleti dondur
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			FOnMontageBlendingOutStarted OnBlendOut;
			OnBlendOut.BindUObject(this, &ASLCharacterBase::OnDeathMontageBlendingOut);
			AnimInstance->Montage_SetBlendingOutDelegate(OnBlendOut, DeathMontage);
		}
		return;
	}

	// Ölüm montajı atanmamışsa yedek: ragdoll
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
}

void ASLCharacterBase::OnDeathMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted)
{
	GetMesh()->bPauseAnims = true;
}

void ASLCharacterBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LinkMeshParts();   // editör önizlemesinde de kafa gövdeyle birlikte görünsün
}

void ASLCharacterBase::LinkMeshParts()
{
	// Parçalı karakterler (ayrı kafa, zırh): gövdeye takılı her iskelet mesh'i gövdenin pozunu izler
	TArray<USceneComponent*> MeshChildren;
	GetMesh()->GetChildrenComponents(/*bIncludeAllDescendants*/ false, MeshChildren);
	for (USceneComponent* Child : MeshChildren)
	{
		if (USkeletalMeshComponent* Part = Cast<USkeletalMeshComponent>(Child))
		{
			Part->SetLeaderPoseComponent(GetMesh());
		}
	}
	HidePrefixedBones();
}

void ASLCharacterBase::HidePrefixedBones()
{
	if (HiddenBonePrefixes.IsEmpty() || !GetMesh()) return;

	USkeletalMeshComponent* Body = GetMesh();
	for (int32 i = 0; i < Body->GetNumBones(); ++i)
	{
		const FName Bone = Body->GetBoneName(i);
		const FString Name = Bone.ToString();
		for (const FString& Prefix : HiddenBonePrefixes)
		{
			if (!Prefix.IsEmpty() && Name.StartsWith(Prefix, ESearchCase::IgnoreCase))
			{
				Body->HideBoneByName(Bone, EPhysBodyOp::PBO_None);
				break;
			}
		}
	}
}
