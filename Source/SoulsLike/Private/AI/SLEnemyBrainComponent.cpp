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
#include "AI/SLBossRules.h"
#include "AI/SLMoveSet.h"
#include "Characters/SLCharacterBase.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "SLGameplayTags.h"

namespace
{
	TAutoConsoleVariable<int32> CVarSLDebugBoss(
		TEXT("SL.Debug.Boss"), 0,
		TEXT("1: bossun üstünde seri adı, faz ve açılış kalan süresi yazar."));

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

USLEnemyBrainComponent* USLEnemyBrainComponent::FindFor(const AController* Controller)
{
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	return Pawn ? Pawn->FindComponentByClass<USLEnemyBrainComponent>() : nullptr;
}

void USLEnemyBrainComponent::BeginPlay()
{
	Super::BeginPlay();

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
	UE_LOG(LogTemp, Warning, TEXT("%s"), *Message);
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 8.f, FColor::Orange, Message);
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
	// Oyuncu dibindeyse nefes aldırma
	const float PressureScale = IsUnderPressure() ? P.PressureIntervalScale : 1.f;
	return Base * AggressionScale * PressureScale * Scale;
}

bool USLEnemyBrainComponent::IsUnderPressure() const
{
	const ASLEnemyCharacter* Enemy = Cast<ASLEnemyCharacter>(GetOwner());
	const float Range = PersonalityOrDefault(Personality).PressureRange;
	// FindMeleeTarget: yapay zekânın hedefi, menzil içindeyse (yön fark etmez)
	return Enemy && Range > 0.f && Enemy->FindMeleeTarget(Range, 180.f) != nullptr;
}

bool USLEnemyBrainComponent::IsBusy() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC) return false;

	return ASC->HasAnyMatchingGameplayTags(GetBusyTags());
}

FGameplayTagContainer USLEnemyBrainComponent::GetBusyTags()
{
	FGameplayTagContainer BusyTags;
	BusyTags.AddTag(SLGameplayTags::State_Staggered);
	BusyTags.AddTag(SLGameplayTags::State_Down);
	BusyTags.AddTag(SLGameplayTags::State_HitReact);
	BusyTags.AddTag(SLGameplayTags::State_Dead);
	BusyTags.AddTag(SLGameplayTags::State_PhaseShift);
	BusyTags.AddTag(SLGameplayTags::State_BeingExecuted);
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

	const USLAttackTokenSubsystem* Tokens = USLAttackTokenSubsystem::Get(this);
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

	const USLEnemyPersonality& P = PersonalityOrDefault(Personality);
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
	const USLEnemyPersonality& P = PersonalityOrDefault(Personality);
	if (IsUnderPressure() && FMath::FRand() < P.ChainAttackChance)
	{
		NextAttackTime = Now() + FMath::FRandRange(FMath::Min(P.ChainAttackDelay.X, P.ChainAttackDelay.Y),
			FMath::Max(P.ChainAttackDelay.X, P.ChainAttackDelay.Y));
		return;
	}
	NextAttackTime = Now() + RollAttackInterval(1.f);
}

// ---------------------------------------------------------------------------
// Seriler (boss)
// ---------------------------------------------------------------------------

bool USLEnemyBrainComponent::HasMoveSet() const
{
	return MoveSet && !MoveSet->Strings.IsEmpty();
}

int32 USLEnemyBrainComponent::ChooseString(float Distance) const
{
	if (!HasMoveSet()) return INDEX_NONE;

	TArray<SLBossRules::FStringCandidate> Candidates;
	Candidates.Reserve(MoveSet->Strings.Num());
	for (int32 i = 0; i < MoveSet->Strings.Num(); ++i)
	{
		const FSLAttackString& String = MoveSet->Strings[i];
		if (String.Links.IsEmpty() || !String.Links[0].Ability) continue;

		SLBossRules::FStringCandidate& C = Candidates.AddDefaulted_GetRef();
		C.Index = i;
		C.MinRange = String.MinRange;
		C.MaxRange = String.MaxRange;
		C.Weight = String.Weight;
		C.CooldownUntil = StringCooldownUntil.IsValidIndex(i) ? StringCooldownUntil[i] : 0.f;
		C.PhaseMask = String.PhaseMask;
	}
	return SLBossRules::ChooseString(Candidates, Distance, Now(), Phase, LastStringIndex, RepeatPenalty,
		MaxApproachDistance, FMath::FRand());
}

const FSLAttackString* USLEnemyBrainComponent::GetString(int32 Index) const
{
	return MoveSet && MoveSet->Strings.IsValidIndex(Index) ? &MoveSet->Strings[Index] : nullptr;
}

void USLEnemyBrainComponent::BeginOpening(int32 StringIndex, bool bWhiffed)
{
	const FSLAttackString* String = GetString(StringIndex);
	if (!String || !GetWorld()) return;

	const float Duration = SLBossRules::OpeningDuration(String->OpeningTime, String->WhiffOpeningBonus, bWhiffed,
		Phase, MoveSet->Phase2OpeningScale);
	if (Duration <= 0.f) return;

	OpeningEndTime = Now() + Duration;
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		ASC->SetLooseGameplayTagCount(SLGameplayTags::State_Opening, 1);
	}
}

void USLEnemyBrainComponent::TickOpening()
{
	if (!IsInOpening() || Now() < OpeningEndTime) return;

	OpeningEndTime = 0.f;
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		ASC->SetLooseGameplayTagCount(SLGameplayTags::State_Opening, 0);
	}
}

void USLEnemyBrainComponent::NotifyStringFinished(int32 StringIndex)
{
	bAttacking = false;
	LastStringIndex = StringIndex;
	CurrentStringIndex = INDEX_NONE;
	if (GetString(StringIndex))
	{
		if (StringCooldownUntil.Num() < MoveSet->Strings.Num())
		{
			StringCooldownUntil.SetNumZeroed(MoveSet->Strings.Num());
		}
		StringCooldownUntil[StringIndex] = Now() + MoveSet->Strings[StringIndex].Cooldown;
	}
	// Seriler arası kısa nefes: kişiliğin AttackInterval'ı (boss için 0,3-0,6 sn)
	NextAttackTime = Now() + RollAttackInterval(1.f);
}

void USLEnemyBrainComponent::DrawBossDebug() const
{
	const FSLAttackString* String = GetString(CurrentStringIndex);
	const FString Text = FString::Printf(TEXT("Faz %d | %s | %s"), Phase,
		String ? *String->Name.ToString() : TEXT("-"),
		IsInOpening() ? *FString::Printf(TEXT("ACIK %.1f"), OpeningEndTime - Now()) : TEXT(""));
	DrawDebugString(GetWorld(), FVector(0.f, 0.f, 120.f), Text, GetOwner(),
		IsInOpening() ? FColor::Green : FColor::White, 0.f, true, 1.2f);
}

void USLEnemyBrainComponent::SetPhase(int32 NewPhase)
{
	Phase = FMath::Max(NewPhase, 1);
	if (Phase >= 2 && Personality2) Personality = Personality2;
}

void USLEnemyBrainComponent::NotifyEngaged()
{
	bEngaged = true;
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
	TickOpening();
	if (HasMoveSet() && CVarSLDebugBoss.GetValueOnGameThread() > 0) DrawBossDebug();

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

void USLEnemyBrainComponent::UpdateReading(const AActor* Target, const UAbilitySystemComponent* TargetASC)
{
	const bool bHeavyWindup = TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Attack_Heavy_Windup);
	const bool bWindup = bHeavyWindup || TargetASC->HasMatchingGameplayTag(SLGameplayTags::State_Attack_Light_Windup);
	const bool bTargetAttacking = bWindup || IsMeleeActive(TargetASC);
	const float Time = Now();

	// 1. Yeni bir saldırının hazırlığını gördü: tepki süresi başlar
	if (bWindup && !bPrevTargetWindup && Reaction == ESLReaction::None && !bAttacking && !IsInOpening() && !IsBusy()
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
		if (IsBusy() || bAttacking || IsInOpening())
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
		if (bParryWindow)
		{
			// Hazırlık bitti (kılıç iniyor): pencere ParryActiveTime sonra kapanır, sonrası normal blok
			if (!bWindup && ParryCloseTime <= 0.f) ParryCloseTime = Time + ParryActiveTime;
			if (ParryCloseTime > 0.f && Time >= ParryCloseTime) SetParrying(false);
		}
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

	// Ağır saldırı bloğu kırar: önce kaçmayı dener. Hafif saldırı: nadiren kaçış, sonra parry, sonra blok.
	bool bDone = false;
	if (bHeavy)
	{
		bDone = (FMath::FRand() < P.DodgeChance && TryDodge(Target))
			|| (FMath::FRand() < P.BlockChance && TryBlock());
	}
	else
	{
		bDone = (FMath::FRand() < P.LightDodgeChance && TryDodge(Target))
			|| (FMath::FRand() < P.ParryChance && TryParry())
			|| (FMath::FRand() < P.BlockChance && TryBlock());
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

bool USLEnemyBrainComponent::TryParry()
{
	if (!TryBlock()) return false;
	SetParrying(true);
	return true;
}

void USLEnemyBrainComponent::SetParrying(bool bParrying)
{
	// Oyuncunun parry'siyle aynı tag: ResolveHit bunu görünce saldıranı savuşturur
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		ASC->SetLooseGameplayTagCount(SLGameplayTags::State_Parrying, bParrying ? 1 : 0);
	}
	bParryWindow = bParrying;
	ParryCloseTime = 0.f;
}

void USLEnemyBrainComponent::StopBlocking()
{
	// Oyuncunun tuşu bırakması gibi: blok yeteneği "End" bölümünü oynar
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(GetOwner(),
		SLGameplayTags::Event_Input_BlockReleased, FGameplayEventData());
}

void USLEnemyBrainComponent::EndReaction()
{
	if (bParryWindow) SetParrying(false);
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
