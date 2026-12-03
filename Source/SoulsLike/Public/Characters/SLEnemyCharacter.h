// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SLCharacterBase.h"
#include "Combat/SLLockOnTargetInterface.h"
#include "SLEnemyCharacter.generated.h"

class UStateTree;
class USLEnemyBrainComponent;
class UWidgetComponent;

UCLASS()
class SOULSLIKE_API ASLEnemyCharacter : public ASLCharacterBase, public ISLLockOnTargetInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ASLEnemyCharacter();

	UStateTree* GetStateTree() const { return BehaviorStateTree; }

	// Hedef varken: hareket yönüne değil kontrol yönüne (hedefe) döner, strafe animasyonu oynar
	void SetCombatFacing(bool bInCombat);

	virtual bool IsStrafing() const override { return bCombatFacing; }

	// Saldırı mıknatısı: yapay zekânın hedefi (oyuncu), menzildeyse. Düşman zaten ona bakar, açı kontrolü yok.
	virtual AActor* FindMeleeTarget(float Range, float MaxAngleDegrees) const override;

	USLEnemyBrainComponent* GetBrain() const { return Brain; }

	virtual FVector GetDodgeInput() const override { return PendingDodgeDirection; }

	// Beyin kaçmadan hemen önce yönü verir (dünya, yatay)
	void SetDodgeDirection(const FVector& Direction) { PendingDodgeDirection = Direction.GetSafeNormal2D(); }

	virtual bool HasHyperArmor() const override { return bHyperArmor; }

	// Boss: bitirici öldürmez, MaxHealth'in bu oranı kadar hasar verir (0 = normal düşman)
	bool IsBoss() const { return BossFinisherDamageFraction > 0.f; }
	float GetBossFinisherDamageFraction() const { return BossFinisherDamageFraction; }
	const FText& GetBossName() const { return BossName; }

protected:
	// Savaş kararları: saldırı listesi, kişilik, bekleme süreleri
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI")
	TObjectPtr<USLEnemyBrainComponent> Brain;

	// Kafanın üstünde can ve denge barı (ekran uzayında, kilitliyken ya da dövüşürken görünür)
	UPROPERTY(VisibleAnywhere, Category = "UI")
	TObjectPtr<UWidgetComponent> StatusWidget;

	// Göğüste kilit göstergesi (GetLockOnLocation ile aynı yükseklik)
	UPROPERTY(VisibleAnywhere, Category = "UI")
	TObjectPtr<UWidgetComponent> LockDotWidget;

	// Bu düşmanın davranışı (StateTree, şema: StateTree AI Component). Boss kendi ağacını kullanır.
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	TObjectPtr<UStateTree> BehaviorStateTree;

	// Savaşta yürüme hızı (strafe); savaş dışı hız karakterin varsayılan MaxWalkSpeed'i
	UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "0"))
	float CombatWalkSpeed = 160.f;   // strafe blend space'indeki yürüme hızı (~150-164)

	bool bCombatFacing = false;
	FVector PendingDodgeDirection = FVector::ZeroVector;
	float DefaultWalkSpeed = 0.f;

	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	// Ölünce yapay zekâyı da kapat (StateTree, odak, jeton, beyin)
	virtual void Die(AActor* Killer, UAnimMontage* OverrideMontage = nullptr) override;
	
	FVector GetLockOnLocation() const override;
	
	bool IsLockOnAllowed() const override;

	// Yapay zekâ gelene kadar test için: düşman oyun başında bloğa girer ve hiç bırakmaz
	UPROPERTY(EditAnywhere, Category = "Debug")
	bool bDebugAlwaysBlock = false;

	// Süper zırh: vuruşla irkilmez; yalnızca parry, gard kırılması ya da açılış penceresi durdurur
	UPROPERTY(EditDefaultsOnly, Category = "Boss")
	bool bHyperArmor = false;

	UPROPERTY(EditDefaultsOnly, Category = "Boss", meta = (ClampMin = "0", ClampMax = "1"))
	float BossFinisherDamageFraction = 0.f;

	// Boss barında görünen ad
	UPROPERTY(EditDefaultsOnly, Category = "Boss")
	FText BossName;

private:
	void DebugReblock();

};
