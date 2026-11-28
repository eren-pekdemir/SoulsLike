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

		// Sendeleme bitince tekrar bloğa gir (yapay zekâ gelince bu karar ona geçecek)
		GetAbilitySystemComponent()->RegisterGameplayTagEvent(SLGameplayTags::State_Staggered,
			EGameplayTagEventType::NewOrRemoved).AddWeakLambda(this, [this](const FGameplayTag, int32 Count)
		{
			if (Count != 0 || IsDead()) return;

			// Tag, GA_Stagger daha kapanırken kalkar. Aynı karede blok başlatmak sendelemenin
			// kapanışıyla çakışıyor, o yüzden bir sonraki kareye bırakıyoruz.
			GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (IsDead()) return;

				const bool bStarted = GetAbilitySystemComponent()->TryActivateAbilitiesByTag(
					FGameplayTagContainer(SLGameplayTags::Ability_Block));
				if (!bStarted)
				{
					FGameplayTagContainer Owned;
					GetAbilitySystemComponent()->GetOwnedGameplayTags(Owned);
					GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Orange,
						FString::Printf(TEXT("%s bloga giremedi. Tag'ler: %s"), *GetName(), *Owned.ToStringSimple()));
				}
			}));
		});
	}
}

FVector ASLEnemyCharacter::GetLockOnLocation() const
{
	return GetActorLocation() + FVector(0.f, 0.f , 40.f);
}

bool ASLEnemyCharacter::IsLockOnAllowed() const
{
	return true;
}

