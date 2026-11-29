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

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	
private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category =  "Camera", meta = (AllowPrivateAccess = true))
	TObjectPtr<UCameraComponent> Camera;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category =  "Camera", meta = (AllowPrivateAccess = true))
	TObjectPtr<USpringArmComponent> SpringArm;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category =  "LockOn", meta = (AllowPrivateAccess = true))
	TObjectPtr<USLLockOnComponent> LockComponent;
	
	void TryActivateOrBuffer(TSubclassOf<UGameplayAbility> Ability);

	UPROPERTY() TSubclassOf<UGameplayAbility> BufferedAbility;
	float BufferedTime = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	float InputBufferDuration = 0.3f;
	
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
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> HeavyAttackAction;
	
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
	void HeavyAttack(const FInputActionValue& Value);
	void Dodge(const FInputActionValue& Value);
	void BlockStarted(const FInputActionValue& Value);
	void BlockReleased(const FInputActionValue& Value);

	void HandleLockOnChanged(AActor* NewTarget);

};
