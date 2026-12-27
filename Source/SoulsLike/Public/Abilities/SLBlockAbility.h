// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SLGameplayAbility.h"
#include "SLBlockAbility.generated.h"

UCLASS()
class SOULSLIKE_API USLBlockAbility : public USLGameplayAbility
{
	GENERATED_BODY()
public:
	USLBlockAbility();
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	
	UFUNCTION() void OnMontageFinished();
	
	UPROPERTY(EditDefaultsOnly, Category="Block") TObjectPtr<UAnimMontage> BlockMontage;

	// Ezici darbe (havadan iniş) block'lanınca tüm vücutla oynar (Block Hit 3, kök hareketiyle geri savrulur).
	// Block montajı yalnızca üst gövdede olduğu için ayrı montaj; bitince tuş basılıysa block sürer.
	UPROPERTY(EditDefaultsOnly, Category="Block") TObjectPtr<UAnimMontage> HeavyBlockMontage;

	const UAnimMontage* GetHeavyBlockMontage() const { return HeavyBlockMontage; }
	
	UFUNCTION() void OnBlocked(FGameplayEventData Payload);
	
	UFUNCTION() void OnReleased(FGameplayEventData Payload);

	// Kaçıncı block'lanan darbe (0'dan) için hangi bölüm oynasın: montajda Second varsa
	// First ile sırayla döner (1, 2, 1, 2), yoksa hep First
	static FName PickAlternatingSection(int32 Count, const UAnimMontage* Montage, FName First, FName Second);

	// Karakter olmayan bir saldırgan (fırlatılan uçan kılıç) kılıçla savuşturulur: Parry animasyonları.
	// Kılıçla vuran karakterler normal block'lanır: Hit animasyonları.
	static bool IsDeflection(const AActor* Attacker);

	// Saldırganın darbesi ezici mi (havadan iniş): block'lansa da karakteri geriye savurur (Hit3)
	static bool IsCrushingBlow(const AActor* Attacker);

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	virtual bool CanInterruptHitReact() const override { return true; }

	// Oyuncu blok tuşuna bastığı andan itibaren bu kadar saniye savuşturur (parry). 0 = kapalı.
	// Düşmanlar zamanlamayla değil ParryChance ile savuşturur; pencere yalnızca oyuncuya açılır.
	UPROPERTY(EditDefaultsOnly, Category = "Block|Parry", meta = (ClampMin = "0", ClampMax = "1"))
	float ParryWindow = 0.2f;

private:
	UFUNCTION() void OnParrySuccess(FGameplayEventData Payload);
	UFUNCTION() void OnParryWindowEnd();
	void SetParrying(bool bParrying) const;

	void PlayBlockMontage(FName StartSection);
	void PlayHeavyRecoil();
	UFUNCTION() void OnHeavyRecoilFinished();
	UFUNCTION() void OnHeavyRecoilInterrupted();

	int32 BlockedCount = 0;
	int32 DeflectedCount = 0;
	bool bHeavyRecoil = false;
	bool bReleasedDuringRecoil = false;
};
