// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SLStatBarWidget.generated.h"

class UProgressBar;
class USizeBox;
class UTexture2D;

/**
 * Tek bir değer barı (can, stamina, denge). Widget ağacı kodda kurulur, Blueprint gerekmez.
 * Değer düşünce açık renkli bir "iz" kısa bir süre eski yerinde kalır, sonra erir:
 * oyuncu ne kadar kaybettiğini görür. Değer artınca iz hemen yetişir.
 */
UCLASS()
class SOULSLIKE_API USLStatBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Görünüm: CreateWidget'tan hemen sonra, ekrana eklemeden önce çağır
	void Setup(FVector2D InSize, const FLinearColor& InFillColor, const FLinearColor& InTrailColor);

	// 0..1
	void SetPercent(float InPercent);

	// Dolgu rengini sonradan değiştir (ör. denge kritikken kırmızı)
	void SetFillColor(const FLinearColor& InColor);

	// İki uçtan ortaya doğru erir (varsayılan: soldan sağa dolu, sağdan sola erir)
	void SetFillFromCenter(bool bInFromCenter);
	bool IsFillFromCenter() const { return bFromCenter; }

	// Dolguya doku (fırça darbesi gibi); doku beyaz/gri, dolgu rengiyle boyanır. nullptr: düz renk
	void SetFillTexture(UTexture2D* InTexture);
	const UTexture2D* GetFillTexture() const { return FillTexture; }
	FVector2D GetBarSize() const { return Size; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	static void StyleBar(UProgressBar* Bar, const FLinearColor& Color, UTexture2D* Texture, const FVector2D& BarSize);
	void StyleTrailBackground();

	UPROPERTY() TObjectPtr<USizeBox> Box;
	UPROPERTY() TObjectPtr<UProgressBar> TrailBar;
	UPROPERTY() TObjectPtr<UProgressBar> FillBar;
	UPROPERTY() TObjectPtr<UTexture2D> FillTexture;

	FVector2D Size = FVector2D(300.f, 10.f);
	FLinearColor FillColor = FLinearColor(0.55f, 0.05f, 0.05f);
	FLinearColor TrailColor = FLinearColor(0.9f, 0.75f, 0.6f);

	bool bFromCenter = false;
	float Target = 1.f;
	float Trail = 1.f;
	float TrailHoldTime = 0.f;

	// İz bu kadar bekler, sonra saniyede bu oranla erir
	static constexpr float TrailDelay = 0.5f;
	static constexpr float TrailSpeed = 0.6f;
};
