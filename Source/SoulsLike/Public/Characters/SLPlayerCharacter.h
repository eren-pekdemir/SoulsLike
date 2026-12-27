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
class USLVoiceSet;
class USLEffectTheme;

// Saldırı tuşu (sol tık hafif, F ağır) ve sağ tık basılıyken ne olduğu (PBZ akorları)
enum class ESLAttackButton : uint8 { Light, Heavy };
enum class ESLAttackInput : uint8 { Light, Heavy, Skill1, Skill2 };

UCLASS()
class SOULSLIKE_API ASLPlayerCharacter : public ASLCharacterBase
{
	GENERATED_BODY()

public:
	ASLPlayerCharacter();
	
	bool IsStrafing() const override;

	virtual AActor* FindMeleeTarget(float Range, float MaxAngleDegrees) const override;

	// Hedef uzaklığı (yoksa < 0) aralıktaysa ve saldırı sürmüyorsa atılma kesiği
	// Arada bir: son atılmadan bu yana Cooldown geçmediyse uzakta da normal saldırı
	static bool ShouldLeapSlash(float Distance, float MinRange, float MaxRange, bool bAttacking,
		float TimeSinceLast, float Cooldown);
	TSubclassOf<UGameplayAbility> GetLeapSlashAbility() const { return LeapSlashAbility; }

	// Kilitli yürüyüşte bu yöndeki (0 = ileri, 180 = geri, mutlak derece) hız: strafe blend space'indeki
	// koşu örneğiyle aynı, ayak kaymasın
	static float StrafeSpeedForDirection(float AbsDirectionDegrees);

	// PBZ: sağ tık (blok) basılıyken F = skill 1, sol tık = skill 2; değilse sol tık hafif, F ağır
	static ESLAttackInput ResolveAttackInput(ESLAttackButton Button, bool bBlockHeld);

	bool HasHeavyAttackInput() const { return HeavyAttackAction != nullptr; }
	int32 GetSkillCount() const { return ComboSkills.Num(); }

	// Saldırı sırasında yön tuşuna doğru yumuşak dönüş. Karakterin Tick'inde yapılır: kamera kolu
	// karakterden sonra hesaplandığı için kamera titremez (zamanlayıcı kameradan sonra çalışır, tık tık yapar).
	void BeginAttackSteer(float Speed, float MaxRate);
	void EndAttackSteer() { bAttackSteer = false; }

protected:
	virtual void BeginPlay() override;

public:
	virtual void Tick(float DeltaTime) override;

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
	
	// Yetenek gerçekten başladıysa atılma beklemesini ve skill sırasını ilerletir
	bool TryActivate(TSubclassOf<UGameplayAbility> Ability);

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

public:
	// F zinciri: pencere içindeyse sayaç bir artar, değilse 1'den başlar
	static int32 NextHeavyPress(int32 PreviousPresses, float SecondsSinceLastPress, float ChainWindow);

	// 3. ve sonraki F, Focus yetiyorsa skill
	static bool HeavyPressFiresSkill(int32 PressIndex, float Focus, float SkillCost);

	TSubclassOf<UGameplayAbility> GetHeavyChainSkill() const { return HeavyChainSkill; }

	virtual const USLVoiceSet* GetVoiceSet() const override { return VoiceSet; }
	virtual const USLEffectTheme* GetEffectTheme() const override { return EffectTheme; }

	// Blok tuşu (sağ tık) basıldı/bırakıldı
	void PressBlock();
	void ReleaseBlock();

protected:
	// F F F: pencere içindeki 3. F bu skill (Focus/Sha Chi yetiyorsa), yetmiyorsa ağır saldırı
	UPROPERTY(EditDefaultsOnly, Category = "Skill")
	TSubclassOf<UGameplayAbility> HeavyChainSkill;

	// İki F arası en fazla bu kadar (sn) olursa zincir sürer
	UPROPERTY(EditDefaultsOnly, Category = "Skill", meta = (ClampMin = "0"))
	float HeavyChainWindow = 1.5f;

	// Oyuncunun sesi (saldırı eforu, acı, ölüm); boşsa oyuncu sessiz
	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	TObjectPtr<USLVoiceSet> VoiceSet;

	// Oyuncunun kılıç izi ve vuruş efekti
	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	TObjectPtr<USLEffectTheme> EffectTheme;

	int32 HeavyPresses = 0;
	float LastHeavyPressTime = -100.f;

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
	TSubclassOf<UGameplayAbility> PickChainCloser() const;

	// Kaçış sırasında ya da hemen ardından hafif saldırı: atılma saldırısı (yetenekte "Can Interrupt Dodge" açık olmalı)
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayAbility> DashAttackAbility;

	// Kaçış bittikten sonra bu süre içinde basılan hafif saldırı da atılma saldırısı olur (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0"))
	float DashAttackWindow = 0.3f;

	float LastDodgeEndTime = -100.f;
	bool IsInDashAttackWindow() const;

	// Hedef bu aralıktaysa (cm) saldırı tuşu atılma kesiği oynatır: takla atarak gelir
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayAbility> LeapSlashAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0"))
	float LeapSlashMinRange = 350.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0"))
	float LeapSlashMaxRange = 750.f;

	// Kilit yokken hedef bakış/yön tuşundan en fazla bu kadar sapabilir (derece)
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "180"))
	float LeapSlashMaxAngle = 45.f;

	// Atılma kesiği her uzak saldırıda değil, en az bu kadar arayla (sn)
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0"))
	float LeapSlashCooldown = 8.f;

	float LastLeapSlashTime = -100.f;

	// Saldırı tuşu atılma kesiği mi oynatmalı: hedef uzakta, saldırı sürmüyor, bekleme dolmuş
	bool WantsLeapSlash() const;

	// Vuruştan sonra yön tuşu bu kadar basılıysa saldırı bırakılır (0..1)
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "1"))
	float MoveCancelThreshold = 0.5f;

	void CancelActiveAttack();

public:
	virtual void OnAttackEvaded(AActor* Attacker) override;

	// Kırmızı vuruştan tam zamanında kaçış: yerinde havalanıp havadan kesik + dalış kazandırır (USLEvadeSlashAbility)
	static bool EarnsEvadeSlash(const AActor* Attacker);

	// Bu andan beri kaçış yaptı mı (şu an kaçıyor ya da kaçışı bu andan sonra bitti)
	bool DodgedSince(float Time) const;

protected:
	float LastPhantomStepTime = -100.f;
	
	// F tuşu; ayrıca hafif zincirin kapanış vuruşu (Focus yetmediğinde)
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayAbility> HeavyAttackAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> DodgeAction;

	// F: ağır saldırı (sağ tık basılıyken skill 1)
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> HeavyAttackAction;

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

	// ComboSkills'teki skili başlatır (sağ tık akoru); tutulan blok önce biter
	void UseSkill(int32 SkillIndex);

	// Sağ tık (blok) basılı mı: saldırı tuşları skill akoruna döner
	// Basılı kaldıkça blok yoksa Tick'te yeniden dener (saldırı bitince, darbe tepkisi bloğu kesince)
	bool bBlockHeld = false;

	bool TryStartBlock();

	// Blok başlarken kilit hedefine ya da bu yarıçaptaki en yakın düşmana döner (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0"))
	float BlockFaceRange = 800.f;
	void FaceBlockThreat();
	void Dodge(const FInputActionValue& Value);
	void BlockStarted(const FInputActionValue& Value);
	void BlockReleased(const FInputActionValue& Value);

	void HandleLockOnChanged(AActor* NewTarget);

};
