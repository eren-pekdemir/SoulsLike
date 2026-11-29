// Fill out your copyright notice in the Description page of Project Settings.


#include "Public/Characters/SLEnemyCharacter.h"

#include "AbilitySystemComponent.h"
#include "SLGameplayTags.h"
#include "Engine/Engine.h"
#include "TimerManager.h"


// Sets default values
ASLEnemyCharacter::ASLEnemyCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	// Düşmanın bloğu staminayı değil dengeyi harcar
	bUseGuardBar = true;

	// Gard kırma ağır vuruşla yapılır; bir ağır vuruş daha yetişsin diye pencere uzun
	StaggerDuration = 3.f;
}

// Called when the game starts or when spawned
void ASLEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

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
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Orange,
			FString::Printf(TEXT("%s bloga giremedi. Tag'ler: %s"), *GetName(), *Owned.ToStringSimple()));
	}
}

