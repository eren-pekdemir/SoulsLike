// Çekirdek: kurulum, parçalı gövde, nitelikler, itme. Öteki parçalar: SLCharacterHit.cpp, SLCharacterGuard.cpp, SLCharacterDeath.cpp.

#include "Characters/SLCharacterBase.h"

#include "Abilities/SLAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Characters/SLMovementHelpers.h"
#include "Characters/SLPracticeDummy.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "MotionWarpingComponent.h"
#include "SLGameplayTags.h"
#include "TimerManager.h"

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

float ASLCharacterBase::GetMaxHealth() const
{
	return Attributes ? Attributes->GetMaxHealth() : 0.f;
}

void ASLCharacterBase::MarkFocusSpent()
{
	LastFocusSpendTime = GetWorld()->GetTimeSeconds();
}

void ASLCharacterBase::ApplyPushback(const FVector& FromLocation, float Distance)
{
	if (Distance <= 0.f || IsDead()) return;

	FVector Dir = GetActorLocation() - FromLocation;
	Dir.Z = 0.f;
	if (!Dir.Normalize()) Dir = -GetActorForwardVector();

	const TSharedRef<FRootMotionSource_ConstantForce> Push = SLMovement::MakeDash(TEXT("SLPushback"), Dir, Distance,
		GetDefault<USLCombatFeelSettings>()->PushDuration);
	Push->AccumulateMode = ERootMotionAccumulateMode::Additive;   // saldırı montajının kök hareketiyle toplanır
	Push->Priority = 5;
	GetCharacterMovement()->ApplyRootMotionSource(Push);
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

void ASLCharacterBase::BeginPlay()
{
	Super::BeginPlay();
	
	AbilitySystem->InitAbilityActorInfo(this, this);

	LinkMeshParts();

	// Can, karakter başına Blueprint'ten (önce üst sınır, sonra değer: clamp'e takılmasın)
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetMaxHealthAttribute(), StartingHealth);
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetHealthAttribute(), StartingHealth);
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetMaxGuardAttribute(), StartingGuard);
	AbilitySystem->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), StartingGuard);

	for (auto AbilityClass : StartupAbilities)
	{
		AbilitySystem->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1));
	}
	
	for (const TSubclassOf<UGameplayEffect>& EffectClass : StartupEffects)
	{
		ApplyEffectToSelf(EffectClass);
	}

	if (RegeneratesGuard())
	{
		GetWorldTimerManager().SetTimer(GuardRegenTimer, this, &ASLCharacterBase::TickGuardRegen,
			GuardRegenInterval, true);
	}
}

bool ASLCharacterBase::SimulatesClothAgainst(const AActor* Target)
{
	return !Target || !Target->IsA<ASLPracticeDummy>();
}

void ASLCharacterBase::SetClothSimulated(bool bSimulate)
{
	TArray<USkeletalMeshComponent*> Meshes;
	GetComponents<USkeletalMeshComponent>(Meshes);
	for (USkeletalMeshComponent* Part : Meshes)
	{
		Part->bDisableClothSimulation = !bSimulate;
	}
}

UAbilitySystemComponent* ASLCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystem;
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
