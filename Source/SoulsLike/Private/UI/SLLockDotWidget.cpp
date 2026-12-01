// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/SLLockDotWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Combat/SLLockOnComponent.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "GameFramework/Pawn.h"

namespace
{
	constexpr float DotSize = 9.f;
	const FLinearColor DotColor(0.95f, 0.92f, 0.85f, 0.95f);
	constexpr float DotFadeSpeed = 8.f;
}

TSharedRef<SWidget> USLLockDotWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Box"));
		Box->SetWidthOverride(DotSize);
		Box->SetHeightOverride(DotSize);
		WidgetTree->RootWidget = Box;

		UBorder* Dot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dot"));
		Dot->SetBrush(FSlateColorBrush(FLinearColor::White));
		Dot->SetBrushColor(DotColor);
		Box->AddChild(Dot);

		// Kare yerine elmas
		Box->SetRenderTransformAngle(45.f);
	}
	return Super::RebuildWidget();
}

void USLLockDotWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const APawn* Player = GetOwningPlayerPawn();
	const USLLockOnComponent* Lock = Player ? Player->FindComponentByClass<USLLockOnComponent>() : nullptr;
	const bool bLocked = Lock && OwnerActor.IsValid() && Lock->GetTarget() == OwnerActor.Get();
	SetRenderOpacity(FMath::FInterpConstantTo(GetRenderOpacity(), bLocked ? 1.f : 0.f, InDeltaTime, DotFadeSpeed));
}
