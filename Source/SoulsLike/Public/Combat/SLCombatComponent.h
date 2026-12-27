#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "Combat/SLCombatTypes.h"
#include "SLCombatComponent.generated.h"

class UNiagaraComponent;
class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USLEffectTheme;
class USLBladeSocketComponent;
class UParticleSystemComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FSLOnWeaponHit, AActor* /*Target*/, const FHitResult& /*Hit*/);

UCLASS()
class SOULSLIKE_API USLCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USLCombatComponent();

	void BeginWeaponTrace(float ExtraRadius = 0.f);
	static float EffectiveTraceRadius(float BaseRadius, float ExtraRadius) { return BaseRadius + FMath::Max(ExtraRadius, 0.f); }

	// Yay kontrolü (yukarıdan, 2B): kılıç ucu PrevTip'ten CurTip'e geçerken Pivot (saldıranın gövdesi) ile uç
	// arasında kalan üçgen, Center'daki Radius yarıçaplı daireye değiyor mu. Hedef kılıç yayının içinde
	// kaldığında (çok yakında) kol ve kabza ona değer; uç onun arkasından geçse de vuruş sayılır.
	static bool SwingSweepsOver(const FVector2D& Pivot, const FVector2D& PrevTip, const FVector2D& CurTip,
		const FVector2D& Center, float Radius);

	// Kılıcın bu karedeki yükseklik aralığı hedef kapsülünün boyuyla kesişiyor mu
	static bool HeightOverlaps(float BladeMinZ, float BladeMaxZ, float CapsuleCenterZ, float CapsuleHalfHeight);
	void EndWeaponTrace();

	FSLOnWeaponHit OnWeaponHit;

	// Kılıcın hasar penceresi kapandı (WeaponTrace bitti): saldırı iptal penceresini açar
	FSimpleMulticastDelegate OnWeaponTraceEnded;

	// Kılıcın hasar penceresi açıldı: özel hamle kesik yayını burada çıkarır
	FSimpleMulticastDelegate OnWeaponTraceBegan;

	// Son hasar penceresi ne zaman açıldı, bu pencerede kime değdi
	float GetTraceBeginTime() const { return TraceBeginTime; }
	bool HasHitThisWindow(const AActor* Actor) const { return HitActors.Contains(Actor); }

	// Saldırı hazırlığı başladı: düşmansa kılıç ucunda parıltı (ilk adımda) ve efor sesi
	// Renk: renksiz = parlama yok (yalnızca ses ipucu), mavi/kırmızı = kılıçta renkli parlama
	void PlayTelegraph(ESLAttackColor Color, bool bFirstStep, bool bHeavyVoice);

	static bool ShowsGlint(ESLAttackColor Color);

	// sl.DebugWeaponTrace konsol değişkeni açık mı
	static bool IsTraceDebugOn();
	static FLinearColor GlintColorFor(ESLAttackColor Color);

	// Hasar veren isabet: çarpma noktasında vuruş efekti (Combat Feel -> Impact)
	void PlayHitImpact(const FHitResult& Hit, bool bHeavy) const;

	// Efor / acı / ölüm sesi. Yalnızca düşmanlar (oyuncu karakteri sessiz kalır).
	// bForce: şans ve bekleme süresine bakmadan (sendeleme / kırılma inlemesi)
	void PlayVoice(ESLVoice Voice, bool bForce = false);

	// Vuruş flaşı: gövde bir an bu renkte parlar ve söner (Combat Feel -> Hit Flash)
	void PlayHitFlash(const FLinearColor& Color);

	// Ete değen vuruş: kan efekti ve et sesi çarpma noktasında (Combat Feel -> Blood)
	void PlayFleshImpact(const FHitResult& Hit);

	// Vuruş noktasının altındaki zemine kan lekesi (zemin yoksa bir şey yapmaz)
	void SpawnBloodDecal(const FVector& From) const;
	float GetLastVoiceTime() const { return LastVoiceTime; }

	// Kılıç ağzı üzerinde bir nokta (0 = koruma, 1 = uç), dünya koordinatında. Silah yoksa false.
	bool GetBladePoint(float Alpha, FVector& OutPoint, FVector& OutBladeDirection) const;

	// Vuruş penceresi açık mı (kılıç izi taranıyor)
	bool IsTracing() const { return bTracing; }

	// Kılıç ağzının uçları, silah mesh'inin kendi koordinatlarında
	const FVector& GetBladeStart() const { return BladeStart; }
	const FVector& GetBladeEnd() const { return BladeEnd; }

	// Açıkken kılıç izi vuruş pencerelerinden bağımsız yanar (havadan iniş boyunca kırmızı parıltı)
	void SetSustainedTrail(bool bSustained);

	// Kılıcı verilen overlay ile parlatır (uçan kılıçlar kırmızısı). Bir yetenekte açılıp başka birinde
	// (havadan iniş yere değince) söner; seri bozulup hiç sönmezse MaxDuration sonra kendiliğinden söner.
	void SetWeaponGlow(UMaterialInterface* Glow, float MaxDuration);
	void ClearWeaponGlow();
	bool IsWeaponGlowing() const { return bWeaponGlowing; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	void CaptureBladePoints(TArray<FVector>& OutPoints) const;

	// Sahibi temalı bir düşmansa onun efekt rengi, değilse null
	const USLEffectTheme* GetEffectTheme() const;

	// Savurma hissi: ses + kılıç izi (ayarlar: Project Settings -> SoulsLike Combat Feel)
	void PlaySwingSound();
	void StartTrail();
	void PlaySlash();
	void StopTrail();
	void UpdateTrailDirection();
	const class USLMeleeAttackAbility* FindActiveMelee() const;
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

	// Temada Cascade izi varsa: kılıç ağzının iki ucunu soket olarak veren yardımcı ve iz
	bool StartCascadeTrail();

	bool bSustainedTrail = false;
	UPROPERTY()
	TObjectPtr<USLBladeSocketComponent> BladeSockets;
	UPROPERTY()
	TObjectPtr<UParticleSystemComponent> CascadeTrail;

	bool IsEnemy() const;

	// Renkli saldırı ipucu: kılıç ucunda yıldız + gövde parlaması (mavi = parry, kırmızı = kaç)
	void StartTelegraphFlash(bool bHeavy);
	void UpdateTelegraphFlash();
	void StopTelegraphFlash();

	UPROPERTY()
	TObjectPtr<UMaterialBillboardComponent> FlashBillboard;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FlashMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> OverlayMaterial;

	// Parlamadan önce gövdede olan overlay (geri konur)
	UPROPERTY()
	TObjectPtr<UMaterialInterface> PreviousOverlay;

	float TelegraphStartTime = -1.f;

	// Vuruş flaşı aynı overlay yuvasını kullanır (ipucu parlaması varsa onu keser)
	void UpdateHitFlash();
	float HitFlashStartTime = -1.f;
	mutable int32 LastFleshIndex = INDEX_NONE;

	// Parlamadan önce kılıçta olan overlay (geri konur)
	UPROPERTY()
	TObjectPtr<UMaterialInterface> PreWeaponGlowOverlay;
	bool bWeaponGlowing = false;
	FTimerHandle WeaponGlowTimer;

	float LastVoiceTime = -100.f;
	int32 LastVoiceIndex = INDEX_NONE;
	int32 LastLightSwing = INDEX_NONE;
	int32 LastHeavySwing = INDEX_NONE;
	void TraceStep();
	// Düşman kılıcı: uç hedefin arkasından geçse de yayın içindeki hedefe değer (SwingSweepsOver)
	void SweepArcInside(const TArray<FVector>& Previous, const TArray<FVector>& Current, const FCollisionQueryParams& Params);
	void RecordClosestPass(const FVector& BladePoint, const FCollisionQueryParams& Params);   // yalnızca hata ayıklama

	// Kılıç mesh'inin kendi koordinatlarında: korumadan uca (namlu +Y yönünde)
	UPROPERTY(EditDefaultsOnly, Category = "Trace")
	FVector BladeStart = FVector(0.f, 15.f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "Trace")
	FVector BladeEnd = FVector(0.f, 112.f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "Trace")
	int32 PointCount = 5;

	UPROPERTY(EditDefaultsOnly, Category = "Trace")
	float TraceRadius = 8.f;
	float ActiveTraceRadius = 8.f;   // bu pencerenin yarıçapı: TraceRadius + notify'ın eki

	UPROPERTY(EditAnywhere, Category = "Trace")
	bool bDrawDebug = false;   // Kılıç izini görmek için BP'de aç

	// sl.DebugWeaponTrace: açık pencerede kaç hedefe değdi, kılıcın bir piyona en yakın geçişi, taradığı alan
	int32 DebugWindowHits = 0;
	float DebugClosestGap = TNumericLimits<float>::Max();
	FString DebugClosestInfo;
	FBox DebugBladeBox = FBox(ForceInit);

	bool bTracing = false;
	float TraceBeginTime = -100.f;
	TArray<FVector> PreviousPoints;
	TSet<TWeakObjectPtr<AActor>> HitActors;
};