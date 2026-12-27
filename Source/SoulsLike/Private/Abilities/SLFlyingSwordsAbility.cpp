// Fill out your copyright notice in the Description page of Project Settings.

#include "Abilities/SLFlyingSwordsAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Characters/SLMovementHelpers.h"
#include "AIController.h"
#include "Characters/SLCharacterBase.h"
#include "Combat/SLCombatComponent.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLFlyingSword.h"
#include "Combat/SLFlyingSwordRules.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "TimerManager.h"
#include "Materials/MaterialInterface.h"

namespace SLFlyingSwords
{
	const FName RetreatRootMotionName(TEXT("SLSwordsRetreat"));
}

void USLFlyingSwordsAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	// Yakın dövüş akışı (kombo adımları, kılıç izi) burada yok: kendi akışımız var
	USLGameplayAbility::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	bSummonStarted = false;
	Swords.Reset();
	Timers.Reset();
	LaunchTimers.Reset();

	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Oyuncu çok yakınsa önce havalanarak geri sek, kılıçları uzaktan çağır
	const AActor* Target = FindTarget();
	const bool bTooClose = Target && FVector::Dist2D(Target->GetActorLocation(), Character->GetActorLocation())
		< RetreatBelowDistance;
	if (bTooClose && RetreatMontage)
	{
		UAbilityTask_PlayMontageAndWait* Hop =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, RetreatMontage, 1.3f);
		Hop->OnBlendOut.AddDynamic(this, &USLFlyingSwordsAbility::BeginSummon);
		Hop->OnCompleted.AddDynamic(this, &USLFlyingSwordsAbility::BeginSummon);
		// Sekerken darbe yediyse çağırma yok: darbe tepkisi oynasın
		Hop->OnInterrupted.AddDynamic(this, &USLFlyingSwordsAbility::OnInterrupted);
		Hop->OnCancelled.AddDynamic(this, &USLFlyingSwordsAbility::OnInterrupted);
		Hop->ReadyForActivation();
		// Oyuncudan uzağa, yerde sabit hızla (bossun shift atılması gibi); montaj yalnızca görüntü
		const FVector Away = (Character->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
		const float Duration = FMath::Max(RetreatDashDuration, 0.05f);
		Character->GetCharacterMovement()->ApplyRootMotionSource(
			SLMovement::MakeDash(SLFlyingSwords::RetreatRootMotionName, Away, RetreatDashDistance, Duration));
		return;
	}
	BeginSummon();
}

void USLFlyingSwordsAbility::BeginSummon()
{
	if (bSummonStarted || !IsActive()) return;
	bSummonStarted = true;
	SetWeaponGlow(true);

	// Çağırma duruşu (varsa adımın montajı)
	if (!Steps.IsEmpty() && Steps[0].Montage)
	{
		// Darbe tepkisi / sendeleme duruşu bölerse yetenek biter, bekleyen kılıçlar yok olur
		UAbilityTask_PlayMontageAndWait* CastTask =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Steps[0].Montage, PlayRate);
		CastTask->OnInterrupted.AddDynamic(this, &USLFlyingSwordsAbility::OnInterrupted);
		CastTask->OnCancelled.AddDynamic(this, &USLFlyingSwordsAbility::OnInterrupted);
		CastTask->ReadyForActivation();
	}

	UWorld* World = GetWorld();
	if (!World) return;
	FTimerManager& TimerManager = World->GetTimerManager();
	auto Schedule = [this, &TimerManager](float Delay, TFunction<void()> Fn) -> FTimerHandle
	{
		FTimerHandle& TimerHandle = Timers.AddDefaulted_GetRef();
		TimerManager.SetTimer(TimerHandle, FTimerDelegate::CreateWeakLambda(this, MoveTemp(Fn)),
			FMath::Max(Delay, KINDA_SMALL_NUMBER), false);
		return TimerHandle;
	};

	const float AppearStep = SummonTime / SwordCount;
	for (int32 i = 0; i < SwordCount; ++i)
	{
		Schedule(i * AppearStep, [this, i] { SpawnSword(i); });
		LaunchTimers.Add(Schedule(SLFlyingSwordRules::LaunchDelay(i, SummonTime, LaunchInterval), [this, i] { LaunchSword(i); }));
	}
	Schedule(SLFlyingSwordRules::FinishDelay(SwordCount, SummonTime, LaunchInterval, RiseLeadTime),
		[this] { FinishSwords(); });
}

void USLFlyingSwordsAbility::SpawnSword(int32 Index)
{
	ASLCharacterBase* Avatar = Cast<ASLCharacterBase>(GetAvatarActorFromActorInfo());
	UWorld* World = GetWorld();
	if (!Avatar || !World || !IsActive()) return;

	const FVector Location = Avatar->GetActorTransform().TransformPosition(
		SLFlyingSwordRules::ArcSlotOffset(Index, SwordCount, ArcRadius, ArcHeight, ArcForward));
	const AActor* Target = FindTarget();
	const FVector Aim = Target ? Target->GetActorLocation() : Avatar->GetActorLocation() + Avatar->GetActorForwardVector() * 1000.f;

	FActorSpawnParameters Params;
	Params.Owner = Avatar;
	Params.Instigator = Avatar;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* Class = SwordClass ? SwordClass.Get() : ASLFlyingSword::StaticClass();
	ASLFlyingSword* Sword = World->SpawnActor<ASLFlyingSword>(Class, Location, (Aim - Location).Rotation(), Params);
	if (!Sword) return;

	const UStaticMeshComponent* WeaponMesh = Avatar->GetWeaponMesh();
	const USLCombatComponent* Combat = Avatar->FindComponentByClass<USLCombatComponent>();
	Sword->Init(Avatar, WeaponMesh ? WeaponMesh->GetStaticMesh() : nullptr,
		Combat ? Combat->GetBladeStart() : FVector::ZeroVector, Combat ? Combat->GetBladeEnd() : FVector(0, 100, 0),
		SwordDamage, DamageEffect);
	Sword->AttachToActor(Avatar, FAttachmentTransformRules::KeepWorldTransform);
	SLFeedbackFX::SpawnAt(Avatar, SLFeedbackFX::LoadKept(SummonFlash), Location, FRotator::ZeroRotator, 1.f);

	if (Swords.Num() <= Index) Swords.SetNum(Index + 1);
	Swords[Index] = Sword;
}

void USLFlyingSwordsAbility::LaunchSword(int32 Index)
{
	if (!Swords.IsValidIndex(Index) || !IsValid(Swords[Index])) return;
	LaunchSwordActor(Swords[Index]);
	Swords[Index] = nullptr;   // artık kendi başına uçuyor
}

void USLFlyingSwordsAbility::HandOffWaitingSwords()
{
	UWorld* World = GetWorld();
	if (!World) return;
	FTimerManager& TimerManager = World->GetTimerManager();
	TWeakObjectPtr<USLFlyingSwordsAbility> WeakThis(this);
	for (int32 i = 0; i < Swords.Num(); ++i)
	{
		ASLFlyingSword* Sword = Swords[i];
		if (!IsValid(Sword)) continue;
		// Boss havalanırken kılıçlar yerinde kalsın
		Sword->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		const float Remaining = LaunchTimers.IsValidIndex(i) ? TimerManager.GetTimerRemaining(LaunchTimers[i]) : 0.f;
		FTimerHandle Handoff;
		TimerManager.SetTimer(Handoff, FTimerDelegate::CreateWeakLambda(Sword, [WeakThis, Sword]
		{
			if (USLFlyingSwordsAbility* Ability = WeakThis.Get()) Ability->LaunchSwordActor(Sword);
			else if (IsValid(Sword)) Sword->Destroy();
		}), FMath::Max(Remaining, KINDA_SMALL_NUMBER), false);
		Swords[i] = nullptr;   // artık yetenekten bağımsız
	}
}

void USLFlyingSwordsAbility::LaunchSwordActor(ASLFlyingSword* Sword)
{
	if (!IsValid(Sword) || Sword->IsLaunched()) return;
	const AActor* Target = FindTarget();
	const FVector Aim = Target ? Target->GetActorLocation() + FVector(0.f, 0.f, 40.f)
		: Sword->GetActorLocation() + Sword->GetActorForwardVector() * 1000.f;
	Sword->Launch(Aim);
	if (LaunchSound) UGameplayStatics::PlaySoundAtLocation(this, LaunchSound, Sword->GetActorLocation());
}

void USLFlyingSwordsAbility::OnInterrupted()
{
	if (IsActive()) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void USLFlyingSwordsAbility::FinishSwords()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

AActor* USLFlyingSwordsAbility::FindTarget() const
{
	const APawn* Pawn = Cast<APawn>(GetAvatarActorFromActorInfo());
	if (const AAIController* AI = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr)
	{
		if (AActor* Focus = AI->GetFocusActor()) return Focus;
	}
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

void USLFlyingSwordsAbility::SetWeaponGlow(bool bGlow)
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	USLCombatComponent* Combat = Avatar ? Avatar->FindComponentByClass<USLCombatComponent>() : nullptr;
	if (!Combat) return;

	if (!bGlow)
	{
		Combat->ClearWeaponGlow();
		return;
	}
	const UClass* Class = SwordClass ? SwordClass.Get() : ASLFlyingSword::StaticClass();
	Combat->SetWeaponGlow(Class->GetDefaultObject<ASLFlyingSword>()->GlowMaterial, WeaponGlowMaxTime);
}

void USLFlyingSwordsAbility::ClearSwords()
{
	if (UWorld* World = GetWorld())
	{
		for (FTimerHandle& TimerHandle : Timers) World->GetTimerManager().ClearTimer(TimerHandle);
	}
	Timers.Reset();
	for (TObjectPtr<ASLFlyingSword>& Sword : Swords)
	{
		if (IsValid(Sword)) Sword->Destroy();
	}
	Swords.Reset();
}

void USLFlyingSwordsAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	// Normal bitişte (son kılıçtan önce) kalan kılıçlar zamanında fırlar; kesildiyse (sendeleme, ölüm)
	// yuvada bekleyen kılıçlar havada asılı kalmasın
	if (!bWasCancelled) HandOffWaitingSwords();
	ClearSwords();
	// Seri sürüyorsa kılıç havadan iniş yere değene kadar kırmızı kalır; kesildiyse hemen söner
	if (bWasCancelled)
	{
		SetWeaponGlow(false);
		// Geri atılırken sendelediyse kaymaya devam etmesin
		if (const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo()))
		{
			Character->GetCharacterMovement()->RemoveRootMotionSource(SLFlyingSwords::RetreatRootMotionName);
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
