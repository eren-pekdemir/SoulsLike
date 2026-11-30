// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/SLEnemyBrainComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/SLMeleeAttackAbility.h"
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
	PrimaryComponentTick.bCanEverTick = false;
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
	if (!Target || Now() < NextAttackTime || IsBusy()) return false;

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
