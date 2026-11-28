// Fill out your copyright notice in the Description page of Project Settings.


#include "Public/Characters/SLEnemyCharacter.h"

#include "AbilitySystemComponent.h"
#include "SLGameplayTags.h"


// Sets default values
ASLEnemyCharacter::ASLEnemyCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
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

