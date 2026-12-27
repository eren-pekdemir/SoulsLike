// Fill out your copyright notice in the Description page of Project Settings.


#include "Characters/SLEnemyCharacter.h"

#include "AbilitySystemComponent.h"
#include "AI/SLAIController.h"
#include "AI/SLBossPhaseComponent.h"
#include "AI/SLEnemyBrainComponent.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLHitPolish.h"
#include "Combat/SLMusicSubsystem.h"
#include "Combat/SLCinematicSubsystem.h"
#include "Combat/SLPresentationSettings.h"
#include "Sound/SoundBase.h"
#include "Components/WidgetComponent.h"
#include "UI/SLEnemyStatusWidget.h"
#include "UI/SLLockDotWidget.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SLGameplayTags.h"
#include "Engine/Engine.h"
#include "TimerManager.h"
#include "SoulsLike.h"


ASLEnemyCharacter::ASLEnemyCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	// Düşmanın bloğu staminayı değil dengeyi harcar
	bUseGuardBar = true;

	// Gard kırma ağır vuruşla yapılır; bir ağır vuruş daha yetişsin diye pencere uzun
	StaggerDuration = 3.f;

	Brain = CreateDefaultSubobject<USLEnemyBrainComponent>(TEXT("Brain"));

	StatusWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("StatusWidget"));
	StatusWidget->SetupAttachment(GetRootComponent());
	StatusWidget->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	StatusWidget->SetWidgetSpace(EWidgetSpace::Screen);
	StatusWidget->SetDrawAtDesiredSize(true);
	StatusWidget->SetWidgetClass(USLEnemyStatusWidget::StaticClass());
	StatusWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LockDotWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("LockDotWidget"));
	LockDotWidget->SetupAttachment(GetRootComponent());
	LockDotWidget->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	LockDotWidget->SetWidgetSpace(EWidgetSpace::Screen);
	LockDotWidget->SetDrawAtDesiredSize(true);
	LockDotWidget->SetWidgetClass(USLLockDotWidget::StaticClass());
	LockDotWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Sahneye konan ya da sonradan doğan her düşmanı yapay zekâ yönetir
	AIControllerClass = ASLAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Controller'ın yönünü (odağı) yumuşakça takip et; savaş dışında gittiği yöne döner
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
}

void ASLEnemyCharacter::SetCombatFacing(bool bInCombat)
{
	bCombatFacing = bInCombat;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = !bInCombat;
	Move->bUseControllerDesiredRotation = bInCombat;
	Move->MaxWalkSpeed = bInCombat ? CombatWalkSpeed : DefaultWalkSpeed;
}

void ASLEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	DefaultWalkSpeed = GetCharacterMovement()->MaxWalkSpeed;

	// Widget'lar bileşenlerin BeginPlay'inde oluşur: kime ait olduklarını söyle
	if (USLEnemyStatusWidget* Status = Cast<USLEnemyStatusWidget>(StatusWidget->GetUserWidgetObject()))
	{
		Status->SetEnemy(this);
	}
	// Boss'un barı ekranın üstünde (oyuncu HUD'u): kafa üstü bar çift olmasın
	if (IsBoss()) StatusWidget->SetVisibility(false);
	if (USLLockDotWidget* Dot = Cast<USLLockDotWidget>(LockDotWidget->GetUserWidgetObject()))
	{
		Dot->SetOwnerActor(this);
	}

	if (bDebugAlwaysBlock)
	{
		// GA_Block, StartupAbilities listesinde ve Asset Tags'te Ability.Block olmalı
		GetAbilitySystemComponent()->TryActivateAbilitiesByTag(
			FGameplayTagContainer(SLGameplayTags::Ability_Block));

		// Sendeleme ya da yere düşme bitince tekrar bloğa gir (yapay zekâ gelince bu karar ona geçecek)
		for (const FGameplayTag& ReactionTag : TArray<FGameplayTag>{ SLGameplayTags::State_Staggered, SLGameplayTags::State_Down })
		{
			GetAbilitySystemComponent()->RegisterGameplayTagEvent(ReactionTag, EGameplayTagEventType::NewOrRemoved)
				.AddWeakLambda(this, [this](const FGameplayTag, int32 Count)
				{
					if (Count != 0) return;
					// Tag, tepki yeteneği daha kapanırken kalkar; bloğu bir sonraki karede başlat
					GetWorldTimerManager().SetTimerForNextTick(
						FTimerDelegate::CreateUObject(this, &ASLEnemyCharacter::DebugReblock));
				});
		}
	}
}

AActor* ASLEnemyCharacter::FindMeleeTarget(float Range, float MaxAngleDegrees) const
{
	const ASLAIController* AI = Cast<ASLAIController>(GetController());
	AActor* Target = AI ? AI->GetTargetActor() : nullptr;
	const ASLCharacterBase* TargetChar = Cast<ASLCharacterBase>(Target);
	if (!Target || (TargetChar && TargetChar->IsDead())) return nullptr;

	// Saldırı az dışarıdan başlasa da yapışsın (oyuncu geri adım atmış olabilir)
	return FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) <= Range * 1.2f ? Target : nullptr;
}

void ASLEnemyCharacter::Die(AActor* Killer, UAnimMontage* OverrideMontage)
{
	Super::Die(Killer, OverrideMontage);

	// Boss düştü: müzik söner, zafer vurgusu
	if (!PhaseMusic.IsEmpty())
	{
		if (USLMusicSubsystem* Music = USLMusicSubsystem::Get(this))
		{
			Music->StopMusic();
			Music->PlayStinger(SLFeedbackFX::LoadKept(DefeatStinger));
		}
	}
	if (IsBoss())
	{
		if (USLCinematicSubsystem* Cine = USLCinematicSubsystem::Get(this)) Cine->PlayBossDefeat(this);
	}

	bCombatFacing = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = false;
	Brain->SetComponentTickEnabled(false);
	if (ASLAIController* AI = Cast<ASLAIController>(GetController()))
	{
		AI->HandlePawnDied();
	}
}

float ASLEnemyCharacter::GetAttackRateScale() const
{
	// İkinci evrede saldırılar hızlanır
	return Brain && Brain->GetPhase() >= 2 ? GetDefault<USLPresentationSettings>()->Phase2AttackRateScale : 1.f;
}

void ASLEnemyCharacter::PlayPhaseMusic(int32 Phase) const
{
	const int32 Index = SLHitPolish::PhaseTrackIndex(Phase, PhaseMusic.Num());
	if (Index == INDEX_NONE || IsDead()) return;
	if (USLMusicSubsystem* Music = USLMusicSubsystem::Get(this))
	{
		Music->PlayTrack(SLFeedbackFX::LoadKept(PhaseMusic[Index]));
	}
}

FVector ASLEnemyCharacter::GetLockOnLocation() const
{
	return GetActorLocation() + FVector(0.f, 0.f , 40.f);
}

bool ASLEnemyCharacter::IsLockOnAllowed() const
{
	return !IsDead();   // ölünce kilit kendiliğinden bırakılır
}

void ASLEnemyCharacter::DebugReblock()
{
	if (IsDead()) return;

	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();

	// Sendeleme yere düşmeyle kesildiyse hâlâ tepkideyiz: kalkınca tekrar denenecek
	FGameplayTagContainer ReactionTags;
	ReactionTags.AddTag(SLGameplayTags::State_Staggered);
	ReactionTags.AddTag(SLGameplayTags::State_Down);
	if (ASC->HasAnyMatchingGameplayTags(ReactionTags)) return;

	if (!ASC->TryActivateAbilitiesByTag(FGameplayTagContainer(SLGameplayTags::Ability_Block)))
	{
		FGameplayTagContainer Owned;
		ASC->GetOwnedGameplayTags(Owned);
		UE_LOG(LogSoulsLike, Verbose, TEXT("%s bloga giremedi. Tag'ler: %s"), *GetName(), *Owned.ToStringSimple());
	}
}


bool ASLEnemyCharacter::IsKeepingDistance() const
{
	return Brain && Brain->IsKeepingDistance();
}

void ASLEnemyCharacter::OnExhaustionRecovered()
{
	if (Brain) Brain->NotifyRecoveredFromExhaustion();
}

float ASLEnemyCharacter::GetHealthFloor() const
{
	// Faz 2'si olan boss geçişi görmeden ölmez (eşik sersemleme sırasında geçilse bile)
	const USLBossPhaseComponent* Phase = FindComponentByClass<USLBossPhaseComponent>();
	return Phase && !Phase->HasShifted() ? 1.f : 0.f;
}
