// Çekirdek: kurulum, kare başına hareket, kilit yönü. Öteki parçalar: SLPlayerInput.cpp, SLPlayerDefence.cpp.

#include "Characters/SLPlayerCharacter.h"

#include "Abilities/SLAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/SLCameraRigComponent.h"
#include "Combat/SLCombatFeelSettings.h"
#include "Combat/SLLockOnComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "KismetAnimationLibrary.h"
#include "SLGameplayTags.h"

namespace
{
	// Kilitsiz koşu hızı (cm/sn): koşu animasyonunun ayak hızı
	constexpr float FreeRunSpeed = 490.f;

	// TEST: özel hamleleri denemek için Focus hep dolu. Video/yayın öncesi varsayılanı 0 yap.
	TAutoConsoleVariable<int32> CVarInfiniteFocus(
		TEXT("SL.Debug.InfiniteFocus"), 1,
		TEXT("1 = oyuncunun Focus'u hep dolu (özel hamle testi)."));
}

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
	GetCharacterMovement()->MaxWalkSpeed = FreeRunSpeed;

	LockComponent = CreateDefaultSubobject<USLLockOnComponent>(TEXT("LockOnComponent"));
	CameraRig = CreateDefaultSubobject<USLCameraRigComponent>(TEXT("CameraRig"));
	
	
}

bool ASLPlayerCharacter::IsStrafing() const
{
	return LockComponent && LockComponent->IsLockedOn();
}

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

void ASLPlayerCharacter::BeginAttackSteer(float Speed, float MaxRate)
{
	bAttackSteer = Speed > 0.f;
	AttackSteerSpeed = Speed;
	AttackSteerMaxRate = MaxRate;
}

void ASLPlayerCharacter::TickAttackSteer(float DeltaTime)
{
	if (!bAttackSteer) return;

	const FVector InputDir = GetLastMovementInputVector().GetSafeNormal2D();
	if (InputDir.IsNearlyZero()) return;

	// Yumuşak yaklaşma (başta hızlı, yerine otururken yavaş), saniyede en fazla AttackSteerMaxRate derece
	FRotator Rotation = GetActorRotation();
	const float Remaining = FMath::FindDeltaAngleDegrees(Rotation.Yaw, InputDir.Rotation().Yaw);
	const float Eased = Remaining * FMath::Clamp(DeltaTime * AttackSteerSpeed, 0.f, 1.f);
	const float MaxStep = AttackSteerMaxRate * DeltaTime;
	Rotation.Yaw += FMath::Clamp(Eased, -MaxStep, MaxStep);
	SetActorRotation(Rotation);
}

void ASLPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsDead())
	{
		BufferedAbility = nullptr;
		return;
	}
	TickAttackSteer(DeltaTime);

	// Tuş basılıyken blok yoksa (saldırı sürüyordu ya da darbe tepkisi bloğu kesti) ilk fırsatta yeniden başlar
	if (bBlockHeld && !GetAbilitySystemComponent()->HasMatchingGameplayTag(SLGameplayTags::State_Blocking)) TryStartBlock();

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
		if (GetWorld()->GetTimeSeconds() - BufferedTime > BufferedDuration)
		{
			BufferedAbility = nullptr;                         
		}
		else if (TryActivate(BufferedAbility))
		{
			BufferedAbility = nullptr;                         
		}
	}

	if (!IsStrafing())
	{
		GetCharacterMovement()->MaxWalkSpeed = FreeRunSpeed;
		return;
	}

	const float Direction = FMath::Abs(
		UKismetAnimationLibrary::CalculateDirection(GetVelocity(), GetActorRotation()));

	GetCharacterMovement()->MaxWalkSpeed = StrafeSpeedForDirection(Direction);
	
	
}

void ASLPlayerCharacter::HandleLockOnChanged(AActor* NewTarget)
{
	const bool bLocked = NewTarget != nullptr;

	// Serbest: gittiği yöne döner. Kilitli: kameraya, yani hedefe dönük kalır.
	GetCharacterMovement()->bOrientRotationToMovement = !bLocked;
	GetCharacterMovement()->bUseControllerDesiredRotation = bLocked;
}

float ASLPlayerCharacter::StrafeSpeedForDirection(float AbsDirectionDegrees)
{
	// Strafe koşu animasyonlarının ölçülen ayak hızı (yere basan ayağın kayma hızı): 0, 45, 90, 135, 180 derece.
	// BS_1H_Strafe_8Dir'in koşu örnekleri de bu değerlerde; karakter hızı örneğe denk düşer, ayak kaymaz.
	static constexpr float StrafeRunSpeeds[] = { 442.f, 428.f, 296.f, 302.f, 250.f };
	const float Direction = FMath::Clamp(FMath::Abs(AbsDirectionDegrees), 0.f, 180.f);
	const int32 Index = FMath::Min(FMath::FloorToInt(Direction / 45.f), 3);
	const float Alpha = (Direction - Index * 45.f) / 45.f;
	return FMath::Lerp(StrafeRunSpeeds[Index], StrafeRunSpeeds[Index + 1], Alpha);
}
