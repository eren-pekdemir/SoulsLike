// Boss: saldırı serileri, açılış penceresi, faz, giriş sahnesi ve müzik.
// SLEnemyBrainComponent sınıfının parçası; çekirdek SLEnemyBrainComponent.cpp'de.

#include "AI/SLEnemyBrainComponent.h"

#include "Abilities/SLMeleeAttackAbility.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AI/SLBossRules.h"
#include "AI/SLEnemyPersonality.h"
#include "AI/SLMoveSet.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLCinematicSubsystem.h"
#include "Combat/SLPresentationSettings.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "SLGameplayTags.h"
#include "TimerManager.h"

namespace
{
	TAutoConsoleVariable<FString> CVarSLBossTestString(
		TEXT("SL.Boss.TestString"), TEXT(""),
		TEXT("Deneme: boss yalnızca bu seriyi (ad, ad parçası ya da sıra no) tekrar tekrar yapar; ")
		TEXT("bekleme yok, yürümez, her seride başlangıç yerine döner. Boş = kapalı. Ör: SL.Boss.TestString ucan"));

	TAutoConsoleVariable<int32> CVarSLDebugBoss(
		TEXT("SL.Debug.Boss"), 0,
		TEXT("1: bossun üstünde seri adı, faz ve açılış kalan süresi yazar."));
}

bool USLEnemyBrainComponent::HasMoveSet() const
{
	return MoveSet && !MoveSet->Strings.IsEmpty();
}

int32 USLEnemyBrainComponent::GetTestStringIndex() const
{
	const FString Query = SLBossRules::PickTestQuery(CVarSLBossTestString.GetValueOnGameThread(), TestString);
	if (Query.IsEmpty() || !HasMoveSet()) return INDEX_NONE;
	TArray<FName> Names;
	for (const FSLAttackString& String : MoveSet->Strings) Names.Add(String.Name);
	return SLBossRules::FindTestString(Names, Query);
}

bool USLEnemyBrainComponent::UsesAttackTokens() const
{
	return !IsTestLoopActive();
}

bool USLEnemyBrainComponent::HasEngaged() const
{
	const APawn* TargetPawn = Cast<APawn>(GetTarget());
	return bEngaged && TargetPawn && TargetPawn->IsPlayerControlled();
}

void USLEnemyBrainComponent::ResetToTestAnchor(const AActor* Target) const
{
	AActor* Owner = GetOwner();
	if (!Owner) return;
	const FVector Facing = Target ? (Target->GetActorLocation() - TestAnchor).GetSafeNormal2D() : Owner->GetActorForwardVector();
	Owner->TeleportTo(TestAnchor, Facing.IsNearlyZero() ? Owner->GetActorRotation() : Facing.Rotation(), false, true);
}

int32 USLEnemyBrainComponent::ChooseString(float Distance) const
{
	if (!HasMoveSet()) return INDEX_NONE;
	const int32 TestIndex = GetTestStringIndex();
	if (TestIndex != INDEX_NONE) return TestIndex;   // deneme döngüsü: menzil, faz ve bekleme yok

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
		C.bGapCloser = String.bGapCloser;
	}
	return SLBossRules::ChooseString(Candidates, Distance, Now(), Phase, LastStringIndex, RepeatPenalty,
		MaxApproachDistance, FMath::FRand(), bCloseInNext);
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
	if (!HasMoveSet() || CVarSLDebugBoss.GetValueOnGameThread() <= 0) return;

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
	if (bEngaged) UpdateMusic();
}

bool USLEnemyBrainComponent::DeferForBossIntro()
{
	if (!GetDefault<USLPresentationSettings>()->bPlayBossIntro) return false;
	ASLEnemyCharacter* Enemy = Cast<ASLEnemyCharacter>(GetOwner());
	APawn* TargetPawn = Cast<APawn>(GetTarget());
	if (!Enemy || !Enemy->GetIntroMontage() || !TargetPawn || !TargetPawn->IsPlayerControlled()) return false;
	USLCinematicSubsystem* Cine = USLCinematicSubsystem::Get(this);
	if (!Cine) return false;
	if (Cine->IsIntroPlaying()) return true;
	if (Cine->HasPlayedIntro(Enemy)) return false;
	// Davranış ağacının içinden durdurmamak için bir sonraki karede başlat
	TWeakObjectPtr<ASLEnemyCharacter> WeakEnemy = Enemy;
	TWeakObjectPtr<APawn> WeakPlayer = TargetPawn;
	GetWorld()->GetTimerManager().SetTimerForNextTick([WeakEnemy, WeakPlayer]()
	{
		ASLEnemyCharacter* Boss = WeakEnemy.Get();
		USLCinematicSubsystem* Sub = Boss ? USLCinematicSubsystem::Get(Boss) : nullptr;
		if (Sub && !Sub->PlayBossIntro(Boss, WeakPlayer.Get()))
		{
			if (USLEnemyBrainComponent* B = Boss->GetBrain()) B->MarkIntroSkipped();
		}
	});
	return true;
}

void USLEnemyBrainComponent::NotifyEngaged()
{
	if (!bIntroSkipped && DeferForBossIntro()) return;
	bEngaged = true;
	UpdateMusic();
	if (NextAttackTime >= Now()) return;   // zaten bekliyor (saldırı sonrası)
	NextAttackTime = Now() + RollAttackInterval(GetPersonality().FirstAttackDelayScale);
}

void USLEnemyBrainComponent::UpdateMusic() const
{
	// Yalnızca oyuncuyla dövüşürken (galerideki kukla dövüşleri sessiz)
	const APawn* TargetPawn = Cast<APawn>(GetTarget());
	const ASLEnemyCharacter* Enemy = Cast<ASLEnemyCharacter>(GetOwner());
	if (Enemy && TargetPawn && TargetPawn->IsPlayerControlled()) Enemy->PlayPhaseMusic(Phase);
}
