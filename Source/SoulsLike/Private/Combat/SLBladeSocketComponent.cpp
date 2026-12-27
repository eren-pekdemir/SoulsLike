// Fill out your copyright notice in the Description page of Project Settings.

#include "Combat/SLBladeSocketComponent.h"

const FName USLBladeSocketComponent::BladeStartSocket(TEXT("BladeStart"));
const FName USLBladeSocketComponent::BladeEndSocket(TEXT("BladeEnd"));

USLBladeSocketComponent::USLBladeSocketComponent()
{
	// Yalnızca konum verir: çizilmez, çarpışmaz
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetHiddenInGame(true);
	SetCastShadow(false);
	PrimaryComponentTick.bCanEverTick = false;
}

void USLBladeSocketComponent::SetBladePoints(const FVector& InStart, const FVector& InEnd)
{
	BladeStart = InStart;
	BladeEnd = InEnd;
}

bool USLBladeSocketComponent::DoesSocketExist(FName InSocketName) const
{
	return InSocketName == BladeStartSocket || InSocketName == BladeEndSocket;
}

FTransform USLBladeSocketComponent::GetSocketTransform(FName InSocketName, ERelativeTransformSpace TransformSpace) const
{
	if (!DoesSocketExist(InSocketName)) return Super::GetSocketTransform(InSocketName, TransformSpace);

	const FTransform Local(InSocketName == BladeStartSocket ? BladeStart : BladeEnd);
	switch (TransformSpace)
	{
	case RTS_World:     return Local * GetComponentTransform();
	case RTS_Actor:     return Local * GetComponentTransform().GetRelativeTransform(GetOwner() ? GetOwner()->GetActorTransform() : FTransform::Identity);
	case RTS_Component:
	case RTS_ParentBoneSpace:
	default:            return Local;
	}
}
