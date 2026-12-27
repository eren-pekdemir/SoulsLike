// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Combat/SLCombatTypes.h"

/**
 * Boss kararlarının saf hesapları: dünya, aktör ya da rastgelelik yok (zar dışarıdan gelir).
 * Beyin, saldırı görevi, faz bileşeni ve bitirici bunları çağırır; testler doğrudan dener.
 */
namespace SLBossRules
{
	// Dizi halkası yeteneğin rengini ezebilir (ör. Skill 3 kılıçlarla mavi, tek başına kırmızı)
	SOULSLIKE_API ESLAttackColor ResolveLinkColor(bool bOverrideColor, ESLAttackColor LinkColor, ESLAttackColor AbilityColor);

	// Seçim için bir serinin özeti
	struct FStringCandidate
	{
		int32 Index = INDEX_NONE;
		float MinRange = 0.f;
		float MaxRange = 0.f;
		float Weight = 0.f;
		float CooldownUntil = 0.f;
		uint8 PhaseMask = 0b01;   // bit 0 = faz 1, bit 1 = faz 2
		bool bGapCloser = false;  // uzaktan atılarak gelir
	};

	// Ağırlıklı seçim. Faz, bekleme ve menzil (MaxRange + yürüme payı) süzer; menzil dışında
	// yürünmesi gereken seri yarım ağırlık, son kullanılan RepeatPenalty ile çarpılır.
	// Roll01: [0,1) zar. Uygun seri yoksa INDEX_NONE.
	// bCloseInOnly (geri sekmeden sonra): yalnızca atılma serileri, bekleme süresine bakılmaz; uyan yoksa normal seçim.
	SOULSLIKE_API int32 ChooseString(const TArray<FStringCandidate>& Candidates, float Distance, float Now,
		int32 Phase, int32 LastIndex, float RepeatPenalty, float MaxApproach, float Roll01, bool bCloseInOnly = false);

	// Seri sonu savunmasız süre. Faz 2'de yalnızca temel süre kısalır, ıska payı aynen eklenir.
	SOULSLIKE_API float OpeningDuration(float OpeningTime, float WhiffBonus, bool bWhiffed, int32 Phase,
		float Phase2Scale);

	// Can eşiği yukarıdan aşağı ilk kez geçildi mi (ölümcül vuruş faz başlatmaz)
	SOULSLIKE_API bool ShouldStartPhaseShift(float OldHealth, float NewHealth, float MaxHealth, float Threshold,
		bool bAlreadyShifted);

	SOULSLIKE_API float FinisherDamage(float MaxHealth, float Fraction);

	// Seri bitince geri sekme: zar [0,1) şansın altındaysa
	SOULSLIKE_API bool ShouldRetreat(float Chance, float Roll01);

	// Deneme döngüsü için seri bul: sıra numarası, tam ad ya da ad parçası (büyük/küçük harf fark etmez).
	// Boş ya da bulunamazsa INDEX_NONE (döngü kapalı).
	SOULSLIKE_API int32 FindTestString(const TArray<FName>& Names, const FString& Query);

	// Savaş hedefi: görülen oyuncu varsa o, yoksa alıştırma kuklası (skill galerisi), o da yoksa hedef yok
	SOULSLIKE_API AActor* PickCombatTarget(AActor* SeenPlayer, AActor* PracticeTarget);

	// Konsol değeri doluysa o, değilse boss'un Details panelindeki Test String alanı
	SOULSLIKE_API FString PickTestQuery(const FString& Console, const FString& DetailsField);

	// Kombo ıskalasa da sürer: hedef sonraki vuruşun erişimindeyse (dönüp) vurmaya devam eder.
	// Uzaklaştıysa kalan adımlar bırakılır; boss yaklaşıp serinin sonraki halkasıyla devam eder.
	SOULSLIKE_API bool ShouldContinueCombo(float Distance, float Reach);

	// Halka ancak hedef serinin menzilindeyse başlar (galeri dahil): uzaktan başlarsa ilk vuruş boşa gider
	SOULSLIKE_API bool CanStartLink(float Distance, float MaxRange);

	// Yaklaşırken MoveToActor'a verilecek durma mesafesi. MoveToActor buna iki kapsülün yarıçapını da ekler;
	// boss merkezden MaxRange'in %80'inde dursun diye onlar düşülür (kısa menzilli hamleler hiç başlamıyordu)
	SOULSLIKE_API float ApproachAcceptance(float MaxRange, float AgentRadius, float GoalRadius);

	// Halkanın kombo adımları bitti ve iptal penceresi Hold sn'dir açık: toparlanma kuyruğu beklenmeden
	// halka biter (sonraki halka ya da seri hemen başlar). OpenFor: pencere açılalı geçen süre.
	// Kılıç izi açıkken bitmez: iptal penceresi bir kesikle çakışırsa kesik yarıda kalmasın.
	SOULSLIKE_API bool ShouldEndLinkEarly(bool bStepsDone, bool bCancelWindowOpen, bool bWeaponTracing, float OpenFor, float Hold);

	// Saldırı beklerken yerinde durma: boss hiç durmaz (dolaşır), sıradan düşman zar tutarsa durur
	SOULSLIKE_API bool ShouldPauseWhileWaiting(bool bBoss, float PauseChance, float Roll01);

	// Kalan can hasardan büyük değilse bitirici öldürür
	SOULSLIKE_API bool FinisherIsLethal(float Health, float Damage);
}
