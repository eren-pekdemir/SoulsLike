// Fill out your copyright notice in the Description page of Project Settings.

#include "Characters/SLPracticeDummy.h"

#include "AbilitySystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Abilities/SLAttributeSet.h"

ASLPracticeDummy::ASLPracticeDummy()
{
	AutoPossessAI = EAutoPossessAI::Disabled;
	// Hiçbir vuruş canını bitiremesin (öldürücü vuruş bitiriciye dönmesin)
	StartingHealth = 100000.f;

	Head = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(GetMesh());

	// Kuklanın pelerini simüle edilmez (galeride on kukla kareyi ağırlaştırır)
	GetMesh()->bDisableClothSimulation = true;
	Head->bDisableClothSimulation = true;
}

void ASLPracticeDummy::HandleDamage(float Damage, AActor* DamageInstigator)
{
	// Ölmez: can hemen dolar, vurulma tepkisi yine oynar
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(USLAttributeSet::GetHealthAttribute(), GetMaxHealth());
	}
	Super::HandleDamage(Damage, DamageInstigator);
}
