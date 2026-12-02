// Fill out your copyright notice in the Description page of Project Settings.


#include "Public/Characters/SLPlayerCharacter.h"
#include "SLGameplayTags.h"
#include "Abilities/SLMeleeAttackAbility.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "EnhancedInputComponent.h"
#include "KismetAnimationLibrary.h"
#include "Camera/CameraComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLLockOnComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/SLCameraRigComponent.h"
#include "Abilities/SLAttributeSet.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Combat/SLGhostTrailActor.h"
#include "Abilities/SLDashAbility.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// TEST: özel hamleleri denemek için Focus hep dolu. Video/yayın öncesi varsayılanı 0 yap.
	TAutoConsoleVariable<int32> CVarInfiniteFocus(
		TEXT("SL.Debug.InfiniteFocus"), 1,
		TEXT("1 = oyuncunun Focus'u hep dolu (özel hamle testi)."));
}


// Sets default values
ASLPlayerCharacter::ASLPlayerCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	// Savuşturulunca 1 sn kontrolsüz: ceza hissedilsin ama uzun sürmesin
	StaggerDuration = 1.f;

	// Blok Focus (Sha-Chi) harcar: bitince gard kırılır
	bBlockUsesFocus = true;
	HiddenBonePrefixes = { TEXT("weapon_") };   // Guard modelinin belindeki kınlı kılıç; elde katana var

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->TargetArmLength = 300.0f;
	SpringArm->bUsePawnControlRotation = true;
	SpringArm->SetupAttachment(RootComponent);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	bUseControllerRotationYaw = false;
	
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->MaxAcceleration = 1500.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 1800.f;
	GetCharacterMovement()->MaxWalkSpeed = 490.f;
	
	LockComponent = CreateDefaultSubobject<USLLockOnComponent>(TEXT("LockOnComponent"));
	CameraRig = CreateDefaultSubobject<USLCameraRigComponent>(TEXT("CameraRig"));
	
	
}

bool ASLPlayerCharacter::IsStrafing() const
{
	return LockComponent && LockComponent->IsLockedOn();
}

// Called when the game starts or when spawned
void ASLPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	LockComponent->OnLockOnChanged.AddUObject(this, &ASLPlayerCharacter::HandleLockOnChanged);

	// Kaçışın bittiği anı tut: hemen ardından gelen saldırı atılma saldırısı olur
	GetAbilitySystemComponent()->RegisterGameplayTagEvent(SLGameplayTags::State_Dodging, EGameplayTagEventType::NewOrRemoved)
		.AddWeakLambda(this, [this](const FGameplayTag, int32 Count)
		{
			if (Count == 0) LastDodgeEndTime = GetWorld()->GetTimeSeconds();
		});
}

void ASLPlayerCharacter::OnAttackEvaded(AActor* Attacker)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (!Attacker || IsDead() || Now - LastPhantomStepTime < 0.5f) return;   // bir atılmada bir kez
	LastPhantomStepTime = Now;

	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();

	// Saldıranın arkası, ona bakarak
	FVector Behind = Attacker->GetActorLocation() - Attacker->GetActorForwardVector().GetSafeNormal2D() * Feel->BehindDistance;
	Behind.Z = GetActorLocation().Z;
	const FRotator Face(0.f, (Attacker->GetActorLocation() - Behind).Rotation().Yaw, 0.f);

	// Eski yerde bir hayalet kalsın
	ASLGhostTrailActor::SpawnFrom(this);

	// Atılmayı bitir: kök hareketi dursun, hemen saldırılabilsin (atılma saldırısı değil normal saldırı)
	GetCharacterMovement()->RemoveRootMotionSource(USLDashAbility::RootMotionName);
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (Spec.IsActive() && Spec.Ability && Spec.Ability->IsA<USLDodgeAbility>())
		{
			ASC->CancelAbilityHandle(Spec.Handle);
		}
	}
	LastDodgeEndTime = -100.f;

	if (!TeleportTo(Behind, Face, /*bIsATest*/ false, /*bNoCheck*/ false)) return;   // arkası duvar: geçme
	GetCharacterMovement()->StopMovementImmediately();
	if (AController* PC = GetController()) PC->SetControlRotation(Face);

	AddFocus(Feel->PerfectDodgeFocus);
	if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(this))
	{
		Moments->PlayPerfectDodgeMoment(this);
	}
}

void ASLPlayerCharacter::CancelActiveAttack()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (!Spec.IsActive() || !Spec.Ability || !Spec.Ability->IsA<USLMeleeAttackAbility>()) continue;
		const USLMeleeAttackAbility* Attack = Cast<USLMeleeAttackAbility>(Spec.GetPrimaryInstance());
		if (Attack && Attack->CanMoveCancel())
		{
			ASC->CancelAbilityHandle(Spec.Handle);
		}
	}
}

bool ASLPlayerCharacter::IsInDashAttackWindow() const
{
	if (!DashAttackAbility) return false;
	const bool bDodging = GetAbilitySystemComponent()->HasMatchingGameplayTag(SLGameplayTags::State_Dodging);
	return bDodging || GetWorld()->GetTimeSeconds() - LastDodgeEndTime <= DashAttackWindow;
}

// Called every frame
void ASLPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Focus kendiliğinden dolar (son harcamadan bir süre sonra)
	const USLCombatFeelSettings* Feel = GetDefault<USLCombatFeelSettings>();
	if (GetWorld()->GetTimeSeconds() - GetLastFocusSpendTime() >= Feel->FocusRegenDelay)
	{
		AddFocus(Feel->FocusRegenRate * DeltaTime);
	}

	if (CVarInfiniteFocus.GetValueOnGameThread() > 0)
	{
		UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
		ASC->SetNumericAttributeBase(USLAttributeSet::GetFocusAttribute(),
			ASC->GetNumericAttribute(USLAttributeSet::GetMaxFocusAttribute()));
	}
	
	if (BufferedAbility)
	{
		if (GetWorld()->GetTimeSeconds() - BufferedTime > InputBufferDuration)
		{
			BufferedAbility = nullptr;                         
		}
		else if (GetAbilitySystemComponent()->TryActivateAbilityByClass(BufferedAbility))
		{
			BufferedAbility = nullptr;                         
		}
	}

	if (!IsStrafing())
	{
		GetCharacterMovement()->MaxWalkSpeed = 490.f;
		return;
	}

	const float Direction = FMath::Abs(
		UKismetAnimationLibrary::CalculateDirection(GetVelocity(), GetActorRotation()));

	const float Speed = Direction <= 90.f
		? FMath::GetMappedRangeValueClamped(FVector2f(0.f, 90.f), FVector2f(490.f, 320.f), Direction)
		: FMath::GetMappedRangeValueClamped(FVector2f(90.f, 180.f), FVector2f(320.f, 290.f), Direction);

	GetCharacterMovement()->MaxWalkSpeed = Speed;
	
	
}

// Called to bind functionality to input
void ASLPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	
	UEnhancedInputComponent* EIC = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	
	if (PlayerInputComponent)
	{
		EIC->BindAction(MoveAction , ETriggerEvent::Triggered, this, &ASLPlayerCharacter::Move);
		EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASLPlayerCharacter::Look);
		EIC->BindAction(LockOnAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::LockOn);
		EIC->BindAction(LightAttackAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::LightAttack);
		EIC->BindAction(HeavyAttackAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::HeavyAttack);
		EIC->BindAction(DodgeAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::Dodge);
		if (SkillAction1) EIC->BindAction(SkillAction1, ETriggerEvent::Started, this, &ASLPlayerCharacter::Skill1);
		if (SkillAction2) EIC->BindAction(SkillAction2, ETriggerEvent::Started, this, &ASLPlayerCharacter::Skill2);
		EIC->BindAction(BlockAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::BlockStarted);
		EIC->BindAction(BlockAction, ETriggerEvent::Completed, this, &ASLPlayerCharacter::BlockReleased);
	}
}

void ASLPlayerCharacter::Move(const FInputActionValue& Value)
{
	// Savuşturuldu ya da yere düştü: kısa bir süre kontrol yok (cezanın kendisi bu)
	FGameplayTagContainer NoMoveTags;
	NoMoveTags.AddTag(SLGameplayTags::State_Staggered);
	NoMoveTags.AddTag(SLGameplayTags::State_Down);
	if (GetAbilitySystemComponent()->HasAnyMatchingGameplayTags(NoMoveTags)) return;

	// Kılıç vurduktan sonra yön tuşu saldırıyı bırakır (toparlanmayı beklemeden koş).
	// Kombo sürüyorsa (tık beklenmiş) ya da tıklamaya süre tanınmadıysa saldırı kendisi izin vermez.
	if (Value.Get<FVector2D>().SizeSquared() > MoveCancelThreshold * MoveCancelThreshold)
	{
		CancelActiveAttack();
	}

	FVector2D AxisValue = Value.Get<FVector2D>();
	FRotator YawRotation(0.f, GetControlRotation().Yaw,0.f);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	
	AddMovementInput(Forward, AxisValue.Y);
	AddMovementInput(Right, AxisValue.X);
}

void ASLPlayerCharacter::Look(const FInputActionValue& Value)
{
	// Kilitliyken kamerayı lock-on component yönetir
	if (LockComponent->IsLockedOn()) return;

	FVector2D AxisValue = Value.Get<FVector2D>();
	AddControllerYawInput(AxisValue.X);
	AddControllerPitchInput(AxisValue.Y);
}

void ASLPlayerCharacter::LockOn(const FInputActionValue& Value)
{
	LockComponent->ToggleLockOn();
}

void ASLPlayerCharacter::LightAttack(const FInputActionValue& Value)
{
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		this, SLGameplayTags::Event_Input_LightAttack, FGameplayEventData());

	TryActivateOrBuffer(IsInDashAttackWindow() ? DashAttackAbility : LightAttackAbility);
}

void ASLPlayerCharacter::HeavyAttack(const FInputActionValue& Value)
{
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		this, SLGameplayTags::Event_Input_HeavyAttack, FGameplayEventData());

	TryActivateOrBuffer(HeavyAttackAbility);
}

void ASLPlayerCharacter::Skill1(const FInputActionValue& Value)
{
	if (SkillAbility1) TryActivateOrBuffer(SkillAbility1);
}

void ASLPlayerCharacter::Skill2(const FInputActionValue& Value)
{
	if (SkillAbility2) TryActivateOrBuffer(SkillAbility2);
}

void ASLPlayerCharacter::Dodge(const FInputActionValue& Value)
{
	TryActivateOrBuffer(DodgeAbility);
}

void ASLPlayerCharacter::BlockStarted(const FInputActionValue& Value)
{
	// Blok basılı tutulan bir eylem: tampona alınmaz, ya şimdi başlar ya hiç
	GetAbilitySystemComponent()->TryActivateAbilityByClass(BlockAbility);
}

void ASLPlayerCharacter::BlockReleased(const FInputActionValue& Value)
{
	// GA_Block bunu dinler ve montajın "End" bölümüne atlar
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		this, SLGameplayTags::Event_Input_BlockReleased, FGameplayEventData());
}

void ASLPlayerCharacter::HandleLockOnChanged(AActor* NewTarget)
{
	const bool bLocked = NewTarget != nullptr;

	// Serbest: gittiği yöne döner. Kilitli: kameraya, yani hedefe dönük kalır.
	GetCharacterMovement()->bOrientRotationToMovement = !bLocked;
	GetCharacterMovement()->bUseControllerDesiredRotation = bLocked;
}

void ASLPlayerCharacter::TryActivateOrBuffer(TSubclassOf<UGameplayAbility> Ability)
{
	if (GetAbilitySystemComponent()->TryActivateAbilityByClass(Ability))
	{
		BufferedAbility = nullptr;
		return;
	}
	
	BufferedAbility = Ability;
	BufferedTime = GetWorld()->GetTimeSeconds();
}

AActor* ASLPlayerCharacter::FindMeleeTarget(float Range, float MaxAngleDegrees) const
{
	// Yön tuşu basılıysa vuruş o yöne gider (kilitliyken bile başka yöne saldırılabilir)
	const FVector InputDir = GetLastMovementInputVector().GetSafeNormal2D();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(MaxAngleDegrees));

	// Kilitliyse ve yön tuşu başka yeri göstermiyorsa: kilitli hedef (menzilin biraz dışında da olsa)
	if (const ASLCharacterBase* Locked = Cast<ASLCharacterBase>(LockComponent->GetTarget()))
	{
		const FVector ToLocked = (Locked->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		const bool bInputAgrees = InputDir.IsNearlyZero() || FVector::DotProduct(InputDir, ToLocked) >= MinDot;
		if (!Locked->IsDead() && bInputAgrees
			&& FVector::Dist2D(Locked->GetActorLocation(), GetActorLocation()) <= Range * 1.5f)
		{
			return const_cast<ASLCharacterBase*>(Locked);
		}
	}

	// Oyuncunun hareket yönü, yön tuşuna basmıyorsa kameranın baktığı yön.
	// (Karakterin kendi yönü kullanılırsa, yandaki düşmana dönmek için önce yürümek gerekir.)
	const FVector Desired = InputDir.IsNearlyZero()
		? FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector()
		: InputDir;

	AActor* Best = nullptr;
	float BestScore = -TNumericLimits<float>::Max();
	for (TActorIterator<ASLEnemyCharacter> It(GetWorld()); It; ++It)
	{
		ASLEnemyCharacter* Enemy = *It;
		if (Enemy->IsDead()) continue;

		FVector ToEnemy = Enemy->GetActorLocation() - GetActorLocation();
		ToEnemy.Z = 0.f;
		const float Dist = ToEnemy.Size();
		if (Dist > Range) continue;

		const float Dot = FVector::DotProduct(Desired, ToEnemy.GetSafeNormal());
		if (Dot < MinDot) continue;

		// Yöne uygunluk mesafeden daha önemli
		const float Score = Dot * 2.f - Dist / Range;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Enemy;
		}
	}
	return Best;
}
