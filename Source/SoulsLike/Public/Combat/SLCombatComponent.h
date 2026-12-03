#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "Combat/SLCombatTypes.h"
#include "SLCombatComponent.generated.h"

class UNiagaraComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FSLOnWeaponHit, AActor* /*Target*/, const FHitResult& /*Hit*/);

UCLASS()
class SOULSLIKE_API USLCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USLCombatComponent();

	void BeginWeaponTrace();
	void EndWeaponTrace();

	FSLOnWeaponHit OnWeaponHit;

	// Kılıcın hasar penceresi kapandı (WeaponTrace bitti): saldırı iptal penceresini açar
	FSimpleMulticastDelegate OnWeaponTraceEnded;

	// Kılıcın hasar penceresi açıldı: özel hamle kesik yayını burada çıkarır
	FSimpleMulticastDelegate OnWeaponTraceBegan;

	// Saldırı hazırlığı başladı: düşmansa kılıç ucunda parıltı (ilk adımda) ve efor sesi
	void PlayTelegraph(bool bHeavy, bool bFirstStep);

	// Hasar veren isabet: çarpma noktasında vuruş efekti (Combat Feel -> Impact)
	void PlayHitImpact(const FHitResult& Hit, bool bHeavy) const;

	// Efor / acı / ölüm sesi. Yalnızca düşmanlar (oyuncu karakteri sessiz kalır).
	void PlayVoice(ESLVoice Voice);

	// Kılıç ağzı üzerinde bir nokta (0 = koruma, 1 = uç), dünya koordinatında. Silah yoksa false.
	bool GetBladePoint(float Alpha, FVector& OutPoint, FVector& OutBladeDirection) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	void CaptureBladePoints(TArray<FVector>& OutPoints) const;

	// Savurma hissi: ses + kılıç izi (ayarlar: Project Settings -> SoulsLike Combat Feel)
	void PlaySwingSound();
	void StartTrail();
	void PlaySlash();
	void StopTrail();
	void UpdateTrailDirection();
	bool IsHeavySwing() const;

	// Ağır vuruş ya da özel hamle: renkli iz (hafif vuruşta ince iz)
	bool IsHeavyOrSkillSwing() const;

	// Hafif ve ağır iz ayrı bileşenler (kılıç ağzına takılı, savaş boyunca yeniden kullanılır)
	UNiagaraComponent* GetOrCreateTrail(bool bHeavy);

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> LightTrailComponent;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> HeavyTrailComponent;

	// Şu an çizen iz (ikisinden biri)
	UPROPERTY()
	TObjectPtr<UNiagaraComponent> TrailComponent;

	bool IsEnemy() const;

	float LastVoiceTime = -100.f;
	int32 LastVoiceIndex = INDEX_NONE;
	int32 LastLightSwing = INDEX_NONE;
	int32 LastHeavySwing = INDEX_NONE;
	void TraceStep();

	// Kılıç mesh'inin kendi koordinatlarında: korumadan uca (namlu +Y yönünde)
	UPROPERTY(EditDefaultsOnly, Category = "Trace")
	FVector BladeStart = FVector(0.f, 15.f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "Trace")
	FVector BladeEnd = FVector(0.f, 112.f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "Trace")
	int32 PointCount = 5;

	UPROPERTY(EditDefaultsOnly, Category = "Trace")
	float TraceRadius = 8.f;

	UPROPERTY(EditAnywhere, Category = "Trace")
	bool bDrawDebug = false;   // Kılıç izini görmek için BP'de aç

	bool bTracing = false;
	TArray<FVector> PreviousPoints;
	TSet<TWeakObjectPtr<AActor>> HitActors;
};