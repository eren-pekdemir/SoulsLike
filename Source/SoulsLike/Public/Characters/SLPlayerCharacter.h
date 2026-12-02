// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SLCharacterBase.h"
#include "SLPlayerCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputAction;
struct FInputActionValue;
class USLLockOnComponent;
class UGameplayAbility;

UCLASS()
class SOULSLIKE_API ASLPlayerCharacter : public ASLCharacterBase
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ASLPlayerCharacter();
	
	bool IsStrafing() const override;

	virtual AActor* FindMeleeTarget(float Range, float MaxAngleDegrees) const override;

	// Saldırı sırasında yön tuşuna doğru yumuşak dönüş. Karakterin Tick'inde yapılır: kamera kolu
	// karakterden sonra hesaplandığı için kamera titremez (zamanlayıcı kameradan sonra çalışır, tık tık yapar).
	void BeginAttackSteer(float Speed, float MaxRate);
	void EndAttackSteer() { bAttackSteer = false; }

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	
private:
	bool bAttackSteer = false;
	float AttackSteerSpeed = 6.f;
	float AttackSteerMaxRate = 540.f;
	void TickAttackSteer(float DeltaTime);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category =  "Camera", meta = (AllowPrivateAccess = true))
	TObjectPtr<UCameraComponent> Camera;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category =  "Camera", meta = (AllowPrivateAccess = true))
	TObjectPtr<USpringArmComponent> SpringArm;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category =  "LockOn", meta = (AllowPrivateAccess = true))
	TObjectPtr<USLLockOnComponent> LockComponent;

	// Kamera hissi: omuz üstü, kilitli dövüş duruşu, görüş alanı itmesi
	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<class USLCameraRigComponent> CameraRig;
	
	// BufferDuration < 0: InputBufferDuration
	void TryActivateOrBuffer(TSubclassOf<UGameplayAbility> Ability, float BufferDuration = -1.f);

	UPROPERTY() TSubclassOf<UGameplayAbility> BufferedAbility;
	float BufferedTime = 0.f;
	float BufferedDuration = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	float InputBufferDuration = 0.3f;

	// Zincir kapanışı kılıç inene kadar bekleyebilir (sn): son vuruşun başında tıklansa da kaybolmasın
	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ClampMin = "0"))
	float ChainCloserBufferDuration = 0.8f;
	
protected:
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LockOnAction;
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LightAttackAction;
	
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayAbility> LightAttackAbility;

	// Zincir kapanışı: hafif zincirin son vuruşundan sonra bir tık daha = kapanış hamlesi.
	// Focus yetiyorsa bu listedeki özel hamlelerden sıradaki (sırayla döner), yetmiyorsa ağır vuruş
	// (HeavyAttackAbility). Kapanışın kılıcı çekilince sonraki tık yeni zinciri hemen başlatır.
	UPROPERTY(EditDefaultsOnly, Category = "Skill")
	TArray<TSubclassOf<UGameplayAbility>> ComboSkills;

	int32 NextComboSkill = 0;

	// Hafif zincir son vuruşundaysa kapanış hamlesi (özel hamle ya da ağır), değilse boş
	TSubclassOf<UGameplayAbility> PickChainCloser();

	// Kaçış sırasında ya da hemen ardından hafif saldırı: atılma saldırısı (yetenekte "Can Interrupt Dodge" açık olmalı)
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayAbility> DashAttackAbility;

	// Kaçış bittikten sonra bu süre içinde basılan hafif saldırı da atılma saldırısı olur (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0"))
	float DashAttackWindow = 0.3f;

	float LastDodgeEndTime = -100.f;
	bool IsInDashAttackWindow() const;

	// Vuruştan sonra yön tuşu bu kadar basılıysa saldırı bırakılır (0..1)
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "1"))
	float MoveCancelThreshold = 0.5f;

	void CancelActiveAttack();

public:
	virtual void OnAttackEvaded(AActor* Attacker) override;

protected:
	float LastPhantomStepTime = -100.f;
	
	// Ayrı tuşu yok: hafif zincirin kapanış vuruşu (Focus yetmediğinde)
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayAbility> HeavyAttackAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayAbility> DodgeAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> BlockAction;

	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayAbility> BlockAbility;

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void LockOn(const FInputActionValue& Value);
	void LightAttack(const FInputActionValue& Value);
	void Dodge(const FInputActionValue& Value);
	void BlockStarted(const FInputActionValue& Value);
	void BlockReleased(const FInputActionValue& Value);

	void HandleLockOnChanged(AActor* NewTarget);

};
