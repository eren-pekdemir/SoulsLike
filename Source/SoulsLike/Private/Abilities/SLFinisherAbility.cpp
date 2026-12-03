// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/SLFinisherAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "SLGameplayTags.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Characters/SLCharacterBase.h"
#include "Characters/SLEnemyCharacter.h"
#include "AI/SLBossRules.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Animation/AnimMontage.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// Bitiricileri tek tek denemek için: oyun sırasında konsola "SL.Finisher.Index 3" yaz.
	// -1 = normal (duruşa uyanlardan rastgele)
	TAutoConsoleVariable<int32> CVarFinisherIndex(
		TEXT("SL.Finisher.Index"), -1,
		TEXT("Bitirici listesinden bu sıradakini zorla (-1 = rastgele)."));
}

USLFinisherAbility::USLFinisherAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	SetAssetTags(FGameplayTagContainer(SLGameplayTags::Ability_Finisher));

	// Bitirici sırasında hasar alınmaz ve başka eylem başlamaz
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Invulnerable);
	ActivationOwnedTags.AddTag(SLGameplayTags::State_Attacking);

	// Süren saldırıyı ve bloğu keser
	CancelAbilitiesWithTag.AddTag(SLGameplayTags::Ability_Attack);
	CancelAbilitiesWithTag.AddTag(SLGameplayTags::Ability_Block);

	ActivationBlockedTags.AddTag(SLGameplayTags::State_Dead);

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = SLGameplayTags::Event_Finisher;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

const USLFinisherAbility* USLFinisherAbility::FindOn(const UAbilitySystemComponent* ASC)
{
	if (!ASC) return nullptr;

	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (const USLFinisherAbility* Finisher = Cast<USLFinisherAbility>(Spec.Ability))
		{
			// Çalışma anı durumu (son bitirici zamanı) örnekte; örnek yoksa varsayılan nesne
			const UGameplayAbility* Instance = Spec.GetPrimaryInstance();
			return Instance ? Cast<USLFinisherAbility>(Instance) : Finisher;
		}
	}
	return nullptr;
}

bool USLFinisherAbility::Trigger(UAbilitySystemComponent* ASC, AActor* Attacker, AActor* Victim)
{
	if (!ASC || !Victim) return false;

	FGameplayEventData Payload;
	Payload.EventTag = SLGameplayTags::Event_Finisher;
	Payload.Instigator = Attacker;
	Payload.Target = Victim;
	return ASC->HandleGameplayEvent(SLGameplayTags::Event_Finisher, &Payload) > 0;
}

bool USLFinisherAbility::HasEntryFor(ESLFinisherPose Pose) const
{
	if (Pose == ESLFinisherPose::None) return false;

	return Finishers.ContainsByPredicate([Pose](const FSLFinisherEntry& Entry)
	{
		return Entry.Pose == Pose && Entry.AttackerMontage && Entry.VictimMontage;
	});
}

bool USLFinisherAbility::IsLastEnemy(const AActor* Attacker, const AActor* Victim) const
{
	if (!Attacker) return false;

	const float RadiusSq = FMath::Square(LastEnemyRadius);
	for (TActorIterator<ASLEnemyCharacter> It(Attacker->GetWorld()); It; ++It)
	{
		const ASLEnemyCharacter* Enemy = *It;
		if (Enemy == Victim || Enemy == Attacker || Enemy->IsDead()) continue;
		if (FVector::DistSquared(Enemy->GetActorLocation(), Attacker->GetActorLocation()) <= RadiusSq)
		{
			return false;
		}
	}
	return true;
}

bool USLFinisherAbility::RollLethalFinisher(const AActor* Attacker, const AActor* Victim, bool bHeavyHit) const
{
	if (!Attacker) return false;

	if (bAlwaysFinishLastEnemy && IsLastEnemy(Attacker, Victim)) return true;

	const float Now = Attacker->GetWorld()->GetTimeSeconds();
	if (Now - LastFinisherTime < LethalFinisherCooldown) return false;

	const float Chance = bHeavyHit ? HeavyLethalFinisherChance : LethalFinisherChance;
	return FMath::FRand() < Chance;
}

AActor* USLFinisherAbility::FindGroundTarget(const AActor* Attacker) const
{
	if (!Attacker || !HasEntryFor(ESLFinisherPose::Lying)) return nullptr;

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GroundFinisherSearch), false, Attacker);
	Attacker->GetWorld()->OverlapMultiByObjectType(Overlaps, Attacker->GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(GroundFinisherRange), Params);

	AActor* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const ASLCharacterBase* Candidate = Cast<ASLCharacterBase>(Overlap.GetActor());
		if (!Candidate || Candidate->GetFinisherPose() != ESLFinisherPose::Lying) continue;

		FVector ToCandidate = Candidate->GetActorLocation() - Attacker->GetActorLocation();
		ToCandidate.Z = 0.f;
		const float Facing = FVector::DotProduct(Attacker->GetActorForwardVector(), ToCandidate.GetSafeNormal());
		if (Facing < GroundFinisherMinFacingDot) continue;

		const float DistSq = ToCandidate.SizeSquared();
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Overlap.GetActor();
		}
	}
	return Best;
}

void USLFinisherAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	AActor* Attacker = GetAvatarActorFromActorInfo();
	AActor* Target = TriggerEventData ? const_cast<AActor*>(TriggerEventData->Target.Get()) : nullptr;
	ASLCharacterBase* Victim = Cast<ASLCharacterBase>(Target);

	// Hedef bu arada ölmüş olabilir (iki saldırgan aynı anda)
	const ESLFinisherPose Pose = Victim ? Victim->GetFinisherPose() : ESLFinisherPose::None;
	const FSLFinisherEntry* Entry = PickFinisher(Pose);
	if (!Attacker || !Entry)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	LastFinisherTime = Attacker->GetWorld()->GetTimeSeconds();
	const bool bSlowMotion = bSlowMotionAlways || (bSlowMotionOnLastEnemy && IsLastEnemy(Attacker, Victim));
	BeginAlign(Attacker, Victim, *Entry);
	BeginCinematic(Attacker, Victim, *Entry, bSlowMotion);

	// Boss: bitirici canın bir kısmını alır, ancak kalan can yetmiyorsa öldürür. Kurban yerinde
	// (yerde ya da sendeleyerek) kalır, hasar kesik anında (ImpactTime) iner.
	const ASLEnemyCharacter* BossVictim = Cast<ASLEnemyCharacter>(Victim);
	const float BossDamage = BossVictim && BossVictim->IsBoss()
		? SLBossRules::FinisherDamage(Victim->GetMaxHealth(), BossVictim->GetBossFinisherDamageFraction())
		: 0.f;
	if (BossDamage > 0.f && !SLBossRules::FinisherIsLethal(Victim->GetHealth(), BossDamage))
	{
		// Saldıranın montajı bitene kadar yerinde: beyin meşgul sayar, faz geçişi bekler
		if (UAbilitySystemComponent* VictimASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Victim))
		{
			VictimASC->AddLooseGameplayTag(SLGameplayTags::State_BeingExecuted);
		}
		HeldBoss = Victim;
		TWeakObjectPtr<ASLCharacterBase> WeakVictim(Victim);
		TWeakObjectPtr<AActor> WeakAttacker(Attacker);
		Attacker->GetWorldTimerManager().SetTimer(BossImpactTimer,
			FTimerDelegate::CreateWeakLambda(Attacker, [WeakVictim, WeakAttacker, BossDamage]()
			{
				if (WeakVictim.IsValid()) WeakVictim->ApplyDirectDamage(BossDamage, WeakAttacker.Get());
			}),
			FMath::Max(Entry->ImpactTime, 0.01f), false);
	}
	else
	{
		// İki montaj aynı karede başlar: kurban ölür, saldıran bitirir
		Victim->DieByFinisher(Attacker, Entry->VictimMontage);
	}

	UAbilityTask_PlayMontageAndWait* MontageTask =
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Entry->AttackerMontage);
	MontageTask->OnCompleted.AddDynamic(this, &USLFinisherAbility::OnMontageCompleted);
	MontageTask->OnBlendOut.AddDynamic(this, &USLFinisherAbility::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &USLFinisherAbility::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &USLFinisherAbility::OnMontageInterrupted);
	MontageTask->ReadyForActivation();
}

const FSLFinisherEntry* USLFinisherAbility::PickFinisher(ESLFinisherPose Pose) const
{
	if (Pose == ESLFinisherPose::None) return nullptr;

	const int32 Forced = CVarFinisherIndex.GetValueOnGameThread();
	if (Forced >= 0)
	{
		const FSLFinisherEntry* Entry = Finishers.IsValidIndex(Forced) ? &Finishers[Forced] : nullptr;
		const bool bUsable = Entry && Entry->Pose == Pose && Entry->AttackerMontage && Entry->VictimMontage;
		GEngine->AddOnScreenDebugMessage(-1, 4.f, bUsable ? FColor::Green : FColor::Orange,
			bUsable
				? FString::Printf(TEXT("Bitirici [%d] %s"), Forced, *GetNameSafe(Entry->AttackerMontage.Get()))
				: FString::Printf(TEXT("Bitirici [%d] bu duruma uymuyor ya da montaji eksik"), Forced));
		return bUsable ? Entry : nullptr;
	}

	TArray<const FSLFinisherEntry*> Candidates;
	for (const FSLFinisherEntry& Entry : Finishers)
	{
		if (Entry.Pose == Pose && Entry.AttackerMontage && Entry.VictimMontage)
		{
			Candidates.Add(&Entry);
		}
	}

	if (Candidates.IsEmpty()) return nullptr;

	const FSLFinisherEntry* Picked = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
	GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor::Green,
		FString::Printf(TEXT("Bitirici [%d] %s"), static_cast<int32>(Picked - Finishers.GetData()),
			*GetNameSafe(Picked->AttackerMontage.Get())));
	return Picked;
}

void USLFinisherAbility::BeginAlign(AActor* Attacker, AActor* Victim, const FSLFinisherEntry& Entry)
{
	// Ayaktaki kurban saldırana döner. Yerdeki kurban döndürülmez: yatış pozu bitiricinin
	// başlangıç pozuyla aynı, döndürürsek beden yerde fırıl fırıl döner.
	FQuat VictimRot = Victim->GetActorQuat();
	const bool bRotateVictim = Entry.Pose == ESLFinisherPose::Standing;
	if (bRotateVictim)
	{
		FVector ToAttacker = Attacker->GetActorLocation() - Victim->GetActorLocation();
		ToAttacker.Z = 0.f;
		if (!ToAttacker.IsNearlyZero())
		{
			VictimRot = ToAttacker.Rotation().Quaternion();
		}
	}

	// Saldıran, kurbanın önünde Distance kadar uzakta, kurbana dönük durur
	const FVector VictimForward = VictimRot.GetForwardVector().GetSafeNormal2D();
	FVector TargetLocation = Victim->GetActorLocation() + VictimForward * Entry.Distance;
	TargetLocation.Z = Attacker->GetActorLocation().Z;   // yükseklik saldıranın kendi zemini

	FRotator TargetRotation = (-VictimForward).Rotation();
	TargetRotation.Yaw += Entry.AttackerYawOffset;

	AlignState.Attacker = Attacker;
	AlignState.Victim = Victim;
	AlignState.AttackerFrom = Attacker->GetActorTransform();
	AlignState.AttackerTo = FTransform(TargetRotation, TargetLocation);
	AlignState.VictimFrom = Victim->GetActorQuat();
	AlignState.VictimTo = VictimRot;
	AlignState.bRotateVictim = bRotateVictim;
	AlignState.StartTime = Attacker->GetWorld()->GetTimeSeconds();

	if (AlignDuration <= 0.f)
	{
		AlignState.StartTime -= 1.f;   // anında son konuma
		TickAlign();
		return;
	}

	TickAlign();
	Attacker->GetWorldTimerManager().SetTimer(AlignTimer,
		FTimerDelegate::CreateUObject(this, &USLFinisherAbility::TickAlign), 1.f / 60.f, true);
}

void USLFinisherAbility::TickAlign()
{
	AActor* Attacker = AlignState.Attacker.Get();
	AActor* Victim = AlignState.Victim.Get();
	if (!Attacker)
	{
		StopAlign();
		return;
	}

	const float Elapsed = Attacker->GetWorld()->GetTimeSeconds() - AlignState.StartTime;
	const float Linear = AlignDuration > 0.f ? FMath::Clamp(Elapsed / AlignDuration, 0.f, 1.f) : 1.f;
	const float Alpha = FMath::SmoothStep(0.f, 1.f, Linear);

	const FVector Location = FMath::Lerp(AlignState.AttackerFrom.GetLocation(), AlignState.AttackerTo.GetLocation(), Alpha);
	const FQuat Rotation = FQuat::Slerp(AlignState.AttackerFrom.GetRotation(), AlignState.AttackerTo.GetRotation(), Alpha);
	// Kurbanın kapsülü ölünce kapanıyor; çarpışma kontrolü olmadan yerleştir
	Attacker->SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);

	if (Victim && AlignState.bRotateVictim)
	{
		Victim->SetActorRotation(FQuat::Slerp(AlignState.VictimFrom, AlignState.VictimTo, Alpha));
	}

	if (Linear >= 1.f)
	{
		StopAlign();
	}
}

void USLFinisherAbility::StopAlign()
{
	if (AActor* Attacker = AlignState.Attacker.Get())
	{
		Attacker->GetWorldTimerManager().ClearTimer(AlignTimer);
	}
}

void USLFinisherAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	StopAlign();
	EndCinematic();
	if (ASLCharacterBase* Boss = HeldBoss.Get())
	{
		if (UAbilitySystemComponent* BossASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss))
		{
			BossASC->RemoveLooseGameplayTag(SLGameplayTags::State_BeingExecuted);
		}
	}
	HeldBoss.Reset();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

FTransform USLFinisherAbility::ComputeCameraTransform(const AActor* Attacker, const AActor* Victim) const
{
	// Hizalama bittiğindeki konumlara göre: kurban yerinde, saldıran kurbanın önünde
	const FVector VictimLoc = Victim->GetActorLocation();
	const FVector AttackerLoc = AlignState.AttackerTo.GetLocation();
	const FVector Line = (AttackerLoc - VictimLoc).GetSafeNormal2D();

	FVector Focus = FMath::Lerp(VictimLoc, AttackerLoc, 0.5f + 0.5f * CameraTowardAttacker);
	Focus.Z = AttackerLoc.Z;

	const FVector Side = FVector::CrossProduct(Line, FVector::UpVector).GetSafeNormal();
	UWorld* World = Attacker->GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FinisherCamera), false, Attacker);
	Params.AddIgnoredActor(Victim);

	// İki yandan duvarı olmayanı seç; ikisi de kapalıysa engele en uzak olanı
	FVector BestLocation = Focus + Side * CameraDistance + FVector(0.f, 0.f, CameraHeight);
	float BestClearance = -1.f;
	for (const float Sign : { 1.f, -1.f })
	{
		FVector Candidate = Focus + Side * (CameraDistance * Sign) + FVector(0.f, 0.f, CameraHeight);
		float Clearance = CameraDistance;
		FHitResult Hit;
		if (World->SweepSingleByChannel(Hit, Focus, Candidate, FQuat::Identity, ECC_Camera,
			FCollisionShape::MakeSphere(12.f), Params))
		{
			Clearance = Hit.Distance;
			Candidate = Hit.Location;
		}
		if (Clearance > BestClearance)
		{
			BestClearance = Clearance;
			BestLocation = Candidate;
		}
	}

	return FTransform((Focus - BestLocation).Rotation(), BestLocation);
}

void USLFinisherAbility::BeginCinematic(AActor* Attacker, AActor* Victim, const FSLFinisherEntry& Entry, bool bSlowMotion)
{
	APlayerController* PC = Cast<APlayerController>(Attacker->GetInstigatorController());
	if (!PC) return;   // yapay zekâ bitirici yaparsa kamera ve ağır çekim yok

	// Bitirici sırasında oyuncu kaydırmasın, kamerayı çevirmesin
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	bInputLocked = true;

	if (bUseCinematicCamera)
	{
		const FTransform CamTransform = ComputeCameraTransform(Attacker, Victim);
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ACameraActor* Cam = Attacker->GetWorld()->SpawnActor<ACameraActor>(
			CamTransform.GetLocation(), CamTransform.Rotator(), SpawnParams))
		{
			Cam->GetCameraComponent()->SetFieldOfView(CameraFOV);
			Cam->GetCameraComponent()->bConstrainAspectRatio = false;
			PC->SetViewTargetWithBlend(Cam, CameraBlendIn, VTBlend_Cubic);
			CinematicCamera = Cam;
		}
	}

	if (bSlowMotion && SlowMotionDilation < 1.f)
	{
		Attacker->GetWorldTimerManager().SetTimer(SlowMotionStartTimer,
			FTimerDelegate::CreateUObject(this, &USLFinisherAbility::StartSlowMotion),
			FMath::Max(Entry.ImpactTime, 0.01f), false);
	}
}

void USLFinisherAbility::StartSlowMotion()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar) return;

	UGameplayStatics::SetGlobalTimeDilation(Avatar, SlowMotionDilation);
	// Zamanlayıcı yavaşlamış zamanda sayar: gerçek süreyi korumak için ölçekle
	Avatar->GetWorldTimerManager().SetTimer(SlowMotionStopTimer,
		FTimerDelegate::CreateUObject(this, &USLFinisherAbility::StopSlowMotion),
		FMath::Max(SlowMotionDuration * SlowMotionDilation, 0.01f), false);
}

void USLFinisherAbility::StopSlowMotion()
{
	if (AActor* Avatar = GetAvatarActorFromActorInfo())
	{
		Avatar->GetWorldTimerManager().ClearTimer(SlowMotionStopTimer);
		UGameplayStatics::SetGlobalTimeDilation(Avatar, 1.f);
	}
}

void USLFinisherAbility::EndCinematic()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar) return;

	FTimerManager& Timers = Avatar->GetWorldTimerManager();
	Timers.ClearTimer(SlowMotionStartTimer);
	if (Timers.IsTimerActive(SlowMotionStopTimer))
	{
		StopSlowMotion();
	}

	APlayerController* PC = Cast<APlayerController>(Avatar->GetInstigatorController());
	if (PC && bInputLocked)
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
	}
	bInputLocked = false;

	if (ACameraActor* Cam = CinematicCamera.Get())
	{
		if (PC)
		{
			PC->SetViewTargetWithBlend(Avatar, CameraBlendOut, VTBlend_Cubic);
		}
		Cam->SetLifeSpan(CameraBlendOut + 0.1f);   // geri geçiş bitince kendini yok etsin
	}
	CinematicCamera.Reset();
}

void USLFinisherAbility::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USLFinisherAbility::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}
