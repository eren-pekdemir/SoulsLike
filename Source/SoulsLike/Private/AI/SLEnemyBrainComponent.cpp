// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/SLEnemyBrainComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Abilities/SLBlockAbility.h"
#include "Abilities/SLDodgeAbility.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "AI/SLAIController.h"
#include "Characters/SLEnemyCharacter.h"
#include "NavigationSystem.h"
#include "AI/SLAttackTokenSubsystem.h"
#include "AI/SLEnemyPersonality.h"
#include "Characters/SLCharacterBase.h"
#include "Engine/World.h"
#include "SLGameplayTags.h"

namespace
{
	// Kişilik atanmadıysa varsayılan ayarlar
	const USLEnemyPersonality& PersonalityOrDefault(const USLEnemyPersonality* Personality)
	{
		return Personality ? *Personality : *GetDefault<USLEnemyPersonality>();
	}
}

USLEnemyBrainComponent::USLEnemyBrainComponent()
{
	// Oyuncuyu okumak için her kare bakar
	PrimaryComponentTick.bCanEverTick = true;
}

void USLEnemyBrainComponent::BeginPlay()
{
	Super::BeginPlay();

	// Parry olasılığı kişilikten gelir (karakterin bloklarken attığı zar)
	if (ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner()))
	{
		Character->SetParryChance(PersonalityOrDefault(Personality).ParryChance);
	}
}

float USLEnemyBrainComponent::Now() const
{
	return GetWorld()->GetTimeSeconds();
}

float USLEnemyBrainComponent::RollAttackInterval(float Scale) const
{
	const USLEnemyPersonality& P = PersonalityOrDefault(Personality);
	const float Base = FMath::FRandRange(FMath::Min(P.AttackInterval.X, P.AttackInterval.Y),
		FMath::Max(P.AttackInterval.X, P.AttackInterval.Y));
	// Saldırganlık 0 -> 1,6 kat bekler, 0,5 -> aynen, 1 -> 0,4 kat
	const float AggressionScale = FMath::Lerp(1.6f, 0.4f, P.Aggression);
	return Base * AggressionScale * Scale;
}

bool USLEnemyBrainComponent::IsBusy() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC) return false;

	FGameplayTagContainer BusyTags;
	BusyTags.AddTag(SLGameplayTags::State_Staggered);
	BusyTags.AddTag(SLGameplayTags::State_Down);
	BusyTags.AddTag(SLGameplayTags::State_HitReact);
	BusyTags.AddTag(SLGameplayTags::State_Dead);
	return ASC->HasAnyMatchingGameplayTags(BusyTags);
}

bool USLEnemyBrainComponent::IsReady(int32 Index, float Distance, bool bAllowApproach) const
{
	const FSLEnemyAttack& Attack = Attacks[Index];
	if (!Attack.Ability || Attack.Weight <= 0.f) return false;
	if (CooldownUntil.IsValidIndex(Index) && Now() < CooldownUntil[Index]) return false;
	if (Distance < Attack.MinRange) return false;

	const float Reach = bAllowApproach ? Attack.MaxRange + MaxApproachDistance : Attack.MaxRange;
	return Distance <= Reach;
}

bool USLEnemyBrainComponent::WantsToAttack(const AActor* Target) const
{
	if (!Target || Now() < NextAttackTime || IsBusy() || Reaction != ESLReaction::None) return false;

	const ASLCharacterBase* TargetChar = Cast<ASLCharacterBase>(Target);
	if (TargetChar && TargetChar->IsDead()) return false;

	const USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(this);
	if (Tokens && !Tokens->CanAcquire(GetOwner())) return false;

	const float Distance = FVector::Dist2D(GetOwner()->GetActorLocation(), Target->GetActorLocation());
	for (int32 i = 0; i < Attacks.Num(); ++i)
	{
		if (IsReady(i, Distance, /*bAllowApproach*/ true)) return true;
	}
	return false;
}

int32 USLEnemyBrainComponent::ChooseAttack(float Distance) const
{
	// Ağırlıklı rastgele: menzilde olan tam ağırlık, yürümesi gereken yarım, son kullanılan cezalı
	TArray<TPair<int32, float>> Candidates;
	float Total = 0.f;
	for (int32 i = 0; i < Attacks.Num(); ++i)
	{
		if (!IsReady(i, Distance, /*bAllowApproach*/ true)) continue;

		float Weight = Attacks[i].Weight;
		if (Distance > Attacks[i].MaxRange) Weight *= 0.5f;
		if (i == LastAttackIndex && Attacks.Num() > 1) Weight *= RepeatPenalty;

		Candidates.Add({ i, Weight });
		Total += Weight;
	}
	if (Candidates.IsEmpty() || Total <= 0.f) return INDEX_NONE;

	float Roll = FMath::FRandRange(0.f, Total);
	for (const TPair<int32, float>& Candidate : Candidates)
	{
		Roll -= Candidate.Value;
		if (Roll <= 0.f) return Candidate.Key;
	}
	return Candidates.Last().Key;
}

const FSLEnemyAttack* USLEnemyBrainComponent::GetAttack(int32 Index) const
{
	return Attacks.IsValidIndex(Index) ? &Attacks[Index] : nullptr;
}

int32 USLEnemyBrainComponent::RollComboSteps(int32 Index) const
{
	const FSLEnemyAttack* Attack = GetAttack(Index);
	if (!Attack) return 1;

	const float ComboChance = PersonalityOrDefault(Personality).ComboChance;
	int32 Steps = 1;
	while (Steps < Attack->MaxComboSteps && FMath::FRand() < ComboChance)
	{
		++Steps;
	}
	return Steps;
}

void USLEnemyBrainComponent::NotifyAttackFinished(int32 Index)
{
	bAttacking = false;
	LastAttackIndex = Index;
	if (const FSLEnemyAttack* Attack = GetAttack(Index))
	{
		if (CooldownUntil.Num() < Attacks.Num())
		{
			CooldownUntil.SetNumZeroed(Attacks.Num());
		}
		CooldownUntil[Index] = Now() + Attack->Cooldown;
	}
	NextAttackTime = Now() + RollAttackInterval(1.f);
}

void USLEnemyBrainComponent::NotifyEngaged()
{
	if (NextAttackTime >= Now()) return;   // zaten bekliyor (saldırı sonrası)
	NextAttackTime = Now() + RollAttackInterval(PersonalityOrDefault(Personality).FirstAttackDelayScale);
}

float USLEnemyBrainComponent::GetTimeUntilNextAttack() const
{
	return FMath::Max(NextAttackTime - Now(), 0.f);
}

// ---------------------------------------------------------------------------
// Oyuncuyu okuma
// ---------------------------------------------------------------------------

namespace
{
	// Oyuncunun saldırı yeteneği çalışıyor mu (hazırlık + vuruş + toparlanma)
	bool IsMeleeActive(const UAbilitySystemComponent* ASC)
	{
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.IsActive() && Spec.Ability && Spec.Ability->IsA<USLMeleeAttackAbility>()) return true;
		}
		return false;
	}
}

AActor* USLEnemyBrainComponent::GetTarget() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const ASLAIController* AI = Pawn ? Cast<ASLAIController>(Pawn->GetController()) : nullptr;
	return AI ? AI->GetTargetActor() : nullptr;
}

void USLEnemyBrainComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AActor* Target = GetTarget();
	const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!TargetASC)
	{
		EndReaction();
		bPrevTargetWindup = bPrevTargetAttacking = bReactedToThisAttack = false;
		return;
	}
	UpdateReading(Target, TargetASC);
}

void USLEnemyBrainComponent::UpdateReading(const AActor* Target, const UAbilitySystemComponent* TargetASC)
{
	const bool bHeavyWindup = TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Attack_Heavy_Windup);
	const bool bWindup = bHeavyWindup || TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Attack_Light_Windup);
	const bool bTargetAttacking = bWindup || IsMeleeActive(TargetASC);
	const float Time = Now();

	// 1. Yeni bir saldırının hazırlığını gördü: tepki süresi başlar
	if (bWindup && !bPrevTargetWindup && Reaction == ESLReaction::None && !bAttacking && !IsBusy()
		&& FVector::Dist2D(GetOwner()->GetActorLocation(), Target->GetActorLocation()) <= ReactRange
		&& IsFacingUs(Target))
	{
		const FVector2D Range = PersonalityOrDefault(Personality).ReactionTime;
		Reaction = ESLReaction::Noticing;
		ReactAt = Time + FMath::FRandRange(FMath::Min(Range.X, Range.Y), FMath::Max(Range.X, Range.Y));
		bNoticedHeavy = bHeavyWindup;
	}

	switch (Reaction)
	{
	case ESLReaction::Noticing:
		if (IsBusy() || bAttacking)
		{
			EndReaction();
		}
		else if (Time >= ReactAt)
		{
			// Hazırlık bitmişse geç kaldı: kılıç zaten iniyor
			if (bWindup) React(Target, bNoticedHeavy);
			else EndReaction();
		}
		break;

	case ESLReaction::Blocking:
	{
		const float Held = Time - ReactionStart;
		if (!IsAbilityActive(USLBlockAbility::StaticClass()))
		{
			EndReaction();   // gard kırıldı ya da sendeledi: blok zaten bitti
		}
		else if ((!bTargetAttacking && Held >= MinBlockTime) || Held >= MaxBlockTime)
		{
			StopBlocking();
			EndReaction();
		}
		break;
	}

	case ESLReaction::Dodging:
		if (!IsAbilityActive(USLDodgeAbility::StaticClass()))
		{
			EndReaction();
		}
		break;

	default:
		break;
	}

	// 2. Oyuncunun saldırısı bitti: karşılık verdiysek açığını cezalandır
	if (bPrevTargetAttacking && !bTargetAttacking)
	{
		if (bReactedToThisAttack && FMath::FRand() < PersonalityOrDefault(Personality).PunishChance)
		{
			NextAttackTime = Time;   // blok bırakılınca hemen saldırır (jeton izin verirse)
		}
		bReactedToThisAttack = false;
	}

	bPrevTargetWindup = bWindup;
	bPrevTargetAttacking = bTargetAttacking;
}

void USLEnemyBrainComponent::React(const AActor* Target, bool bHeavy)
{
	const USLEnemyPersonality& P = PersonalityOrDefault(Personality);

	// Ağır saldırı bloğu kırar: önce kaçmayı dener. Hafif saldırı: önce blok (içinde parry zarı).
	bool bDone = false;
	if (bHeavy)
	{
		bDone = (FMath::FRand() < P.DodgeChance && TryDodge(Target))
			|| (FMath::FRand() < P.BlockChance && TryBlock());
	}
	else
	{
		bDone = (FMath::FRand() < P.BlockChance && TryBlock())
			|| (FMath::FRand() < P.DodgeChance * 0.5f && TryDodge(Target));
	}

	if (bDone)
	{
		bReactedToThisAttack = true;
	}
	else
	{
		EndReaction();   // bu sefer okuyamadı: vuruşu yer
	}
}

bool USLEnemyBrainComponent::TryBlock()
{
	if (!ActivateAbilityOfClass(USLBlockAbility::StaticClass())) return false;
	Reaction = ESLReaction::Blocking;
	ReactionStart = Now();
	return true;
}

bool USLEnemyBrainComponent::TryDodge(const AActor* Target)
{
	ASLEnemyCharacter* Enemy = Cast<ASLEnemyCharacter>(GetOwner());
	if (!Enemy) return false;

	// Yana ya da çapraz geriye: düz geri kaçış ağır saldırının uzun menzilinde kalır
	const FVector Forward = Enemy->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = Enemy->GetActorRightVector().GetSafeNormal2D();
	const float Side = FMath::RandBool() ? 1.f : -1.f;
	const FVector Candidates[] = {
		Right * Side, (Right * Side - Forward).GetSafeNormal2D(),
		-Right * Side, (-Right * Side - Forward).GetSafeNormal2D() };

	const FVector Start = Enemy->GetNavAgentLocation();
	for (const FVector& Dir : Candidates)
	{
		FVector Hit;
		const bool bBlocked = UNavigationSystemV1::NavigationRaycast(Enemy, Start, Start + Dir * DodgeClearance, Hit,
			nullptr, Enemy->GetController());
		if (bBlocked) continue;

		Enemy->SetDodgeDirection(Dir);
		if (!ActivateAbilityOfClass(USLDodgeAbility::StaticClass())) return false;
		Reaction = ESLReaction::Dodging;
		ReactionStart = Now();
		return true;
	}
	return false;   // her yer kapalı
}

void USLEnemyBrainComponent::StopBlocking()
{
	// Oyuncunun tuşu bırakması gibi: blok yeteneği "End" bölümünü oynar
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(GetOwner(),
		SLGameplayTags::Event_Input_BlockReleased, FGameplayEventData());
}

void USLEnemyBrainComponent::EndReaction()
{
	Reaction = ESLReaction::None;
}

bool USLEnemyBrainComponent::IsFacingUs(const AActor* Target) const
{
	const FVector ToUs = (GetOwner()->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(ReactMaxAngle));
	return FVector::DotProduct(Target->GetActorForwardVector().GetSafeNormal2D(), ToUs) >= MinDot;
}

bool USLEnemyBrainComponent::IsAbilityActive(TSubclassOf<UGameplayAbility> AbilityClass) const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC) return false;
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (Spec.IsActive() && Spec.Ability && Spec.Ability->IsA(AbilityClass)) return true;
	}
	return false;
}

bool USLEnemyBrainComponent::ActivateAbilityOfClass(TSubclassOf<UGameplayAbility> AbilityClass) const
{
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC) return false;
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.Ability->IsA(AbilityClass))
		{
			return ASC->TryActivateAbility(Spec.Handle);
		}
	}
	return false;   // düşmanın StartupAbilities listesinde yok
}
