// Çekirdek: saldırı seçimi, bekleme süreleri, meşguliyet. Öteki parçalar: SLEnemyBrainStrings.cpp, SLEnemyBrainReading.cpp.

#include "AI/SLEnemyBrainComponent.h"

#include "Abilities/SLAbilityQuery.h"
#include "Abilities/SLMeleeAttackAbility.h"
#include "Abilities/SLRetreatHopAbility.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AI/SLAIController.h"
#include "AI/SLAttackTokenSubsystem.h"
#include "AI/SLEnemyPersonality.h"
#include "AI/SLMoveSet.h"
#include "Characters/SLCharacterBase.h"
#include "Characters/SLEnemyCharacter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "SLGameplayTags.h"
#include "SoulsLike.h"

USLEnemyBrainComponent::USLEnemyBrainComponent()
{
	// Oyuncuyu okumak için her kare bakar
	PrimaryComponentTick.bCanEverTick = true;
}

USLEnemyBrainComponent* USLEnemyBrainComponent::FindFor(const AController* Controller)
{
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	return Pawn ? Pawn->FindComponentByClass<USLEnemyBrainComponent>() : nullptr;
}

void USLEnemyBrainComponent::BeginPlay()
{
	Super::BeginPlay();
	TestAnchor = GetOwner()->GetActorLocation();

	// Düşman parry'yi zar atarak değil zamanlayarak yapar (TryParry); bloktaki rastgele parry kapalı
	if (ASLCharacterBase* Character = Cast<ASLCharacterBase>(GetOwner()))
	{
		Character->SetParryChance(0.f);
	}

	// Adalet kontrolü: hazırlığı çok kısa (ya da WeaponTrace'i olmayan) saldırıları bildir
	TSet<const USLMeleeAttackAbility*> Checked;
	for (const FSLEnemyAttack& Attack : Attacks)
	{
		const USLMeleeAttackAbility* CDO = Attack.Ability ? Attack.Ability->GetDefaultObject<USLMeleeAttackAbility>() : nullptr;
		if (CDO && !Checked.Contains(CDO)) { Checked.Add(CDO); WarnUnfairWindup(CDO); }
	}
	if (MoveSet)
	{
		for (const FSLAttackString& String : MoveSet->Strings)
		{
			for (const FSLStringLink& Link : String.Links)
			{
				const USLMeleeAttackAbility* CDO = Link.Ability ? Link.Ability->GetDefaultObject<USLMeleeAttackAbility>() : nullptr;
				if (CDO && !Checked.Contains(CDO)) { Checked.Add(CDO); WarnUnfairWindup(CDO); }
			}
		}
	}
}

void USLEnemyBrainComponent::WarnUnfairWindup(const USLMeleeAttackAbility* Ability) const
{
	const float Windup = Ability->GetOpeningWindup();
	// Kare yuvarlaması (0,399 gibi) uyarı vermesin
	constexpr float Tolerance = 0.02f;
	if (Windup >= MinFairWindup - Tolerance) return;

	const FString AbilityName = Ability->GetClass()->GetName();
	const FString Message = Windup < 0.f
		? FString::Printf(TEXT("%s: %s acilis montajinda WeaponTrace yok"), *GetOwner()->GetName(), *AbilityName)
		: FString::Printf(TEXT("%s: %s acilis hazirligi %.2f sn (en az %.2f olmali, oyuncu tepki veremez)"),
			*GetOwner()->GetName(), *AbilityName, Windup, MinFairWindup);
	UE_LOG(LogSoulsLike, Warning, TEXT("%s"), *Message);
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 8.f, FColor::Orange, Message);
}

float USLEnemyBrainComponent::Now() const
{
	return GetWorld()->GetTimeSeconds();
}

const USLEnemyPersonality& USLEnemyBrainComponent::GetPersonality() const
{
	return Personality ? *Personality : *GetDefault<USLEnemyPersonality>();
}

float USLEnemyBrainComponent::RollAttackInterval(float Scale) const
{
	const USLEnemyPersonality& P = GetPersonality();
	const float Base = FMath::FRandRange(FMath::Min(P.AttackInterval.X, P.AttackInterval.Y),
		FMath::Max(P.AttackInterval.X, P.AttackInterval.Y));
	// Saldırganlık 0 -> 1,6 kat bekler, 0,5 -> aynen, 1 -> 0,4 kat
	const float AggressionScale = FMath::Lerp(1.6f, 0.4f, P.Aggression);
	// Oyuncu dibindeyse nefes aldırma
	const float PressureScale = IsUnderPressure() ? P.PressureIntervalScale : 1.f;
	return Base * AggressionScale * PressureScale * Scale;
}

bool USLEnemyBrainComponent::IsUnderPressure() const
{
	const ASLEnemyCharacter* Enemy = Cast<ASLEnemyCharacter>(GetOwner());
	const float Range = GetPersonality().PressureRange;
	// FindMeleeTarget: yapay zekânın hedefi, menzil içindeyse (yön fark etmez)
	return Enemy && Range > 0.f && Enemy->FindMeleeTarget(Range, 180.f) != nullptr;
}

bool USLEnemyBrainComponent::IsBusy() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC) return false;

	return ASC->HasAnyMatchingGameplayTags(GetBusyTags());
}

const FGameplayTagContainer& USLEnemyBrainComponent::GetBusyTags()
{
	static const FGameplayTagContainer BusyTags = FGameplayTagContainer::CreateFromArray(TArray<FGameplayTag>{
		SLGameplayTags::State_Staggered, SLGameplayTags::State_Down, SLGameplayTags::State_HitReact,
		SLGameplayTags::State_Dead, SLGameplayTags::State_PhaseShift, SLGameplayTags::State_BeingExecuted,
		SLGameplayTags::State_Dodging });
	return BusyTags;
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
	if (!Target || Now() < NextAttackTime || IsBusy() || Reaction != ESLReaction::None || IsInOpening()) return false;

	const ASLCharacterBase* TargetChar = Cast<ASLCharacterBase>(Target);
	if (TargetChar && TargetChar->IsDead()) return false;

	const USLAttackTokenSubsystem* Tokens = UsesAttackTokens() ? USLAttackTokenSubsystem::Get(this) : nullptr;
	if (Tokens && !Tokens->CanAcquire(GetOwner())) return false;

	const float Distance = FVector::Dist2D(GetOwner()->GetActorLocation(), Target->GetActorLocation());
	if (HasMoveSet()) return ChooseString(Distance) != INDEX_NONE;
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

	const USLEnemyPersonality& P = GetPersonality();
	const float ComboChance = FMath::Min(P.ComboChance + (IsUnderPressure() ? P.PressureComboBonus : 0.f), 0.95f);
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

	// Zincirleme baskı: oyuncu yakındaysa bazen kısa bir nefesten sonra hemen yeni saldırı
	const USLEnemyPersonality& P = GetPersonality();
	if (IsUnderPressure() && FMath::FRand() < P.ChainAttackChance)
	{
		NextAttackTime = Now() + FMath::FRandRange(FMath::Min(P.ChainAttackDelay.X, P.ChainAttackDelay.Y),
			FMath::Max(P.ChainAttackDelay.X, P.ChainAttackDelay.Y));
		return;
	}
	NextAttackTime = Now() + RollAttackInterval(1.f);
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
	TickOpening();
	DrawBossDebug();

	const AActor* Target = GetTarget();

	// Hedef öldü: savaş bitti, Idle'a dön (cesedin etrafında dönmesin)
	const ASLCharacterBase* TargetChar = Cast<ASLCharacterBase>(Target);
	if (TargetChar && TargetChar->IsDead())
	{
		EndReaction();
		const APawn* Pawn = Cast<APawn>(GetOwner());
		if (ASLAIController* AI = Pawn ? Cast<ASLAIController>(Pawn->GetController()) : nullptr)
		{
			AI->ClearTarget();
		}
		return;
	}

	const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!TargetASC)
	{
		EndReaction();
		bPrevTargetWindup = bPrevTargetAttacking = bReactedToThisAttack = false;
		return;
	}
	UpdateReading(Target, TargetASC);
}

bool USLEnemyBrainComponent::IsAbilityActive(TSubclassOf<UGameplayAbility> AbilityClass) const
{
	return SLAbilityQuery::IsActive(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()), AbilityClass);
}

void USLEnemyBrainComponent::NotifyRecoveredFromExhaustion()
{
	bRecoveryRetreatRequested = true;
	TryRetreat();   // geri atılma yoksa da bekler
	NextAttackTime = FMath::Max(NextAttackTime, Now() + RecoveryAttackDelay);
}

bool USLEnemyBrainComponent::IsKeepingDistance() const
{
	return bRecoveryRetreatRequested && Now() < NextAttackTime;
}

float USLEnemyBrainComponent::GetSecondsUntilNextAttack() const
{
	return FMath::Max(0.f, NextAttackTime - Now());
}

bool USLEnemyBrainComponent::TryRetreat()
{
	if (!ActivateAbilityOfClass(USLRetreatHopAbility::StaticClass())) return false;
	NotifyRetreated();
	return true;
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
