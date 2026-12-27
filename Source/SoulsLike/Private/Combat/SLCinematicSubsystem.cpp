#include "Combat/SLCinematicSubsystem.h"

#include "AIController.h"
#include "AI/SLEnemyBrainComponent.h"
#include "BrainComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLCinematics.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Combat/SLFeedbackFX.h"
#include "Combat/SLPresentationSettings.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	constexpr float CineCameraTick = 1.f / 60.f;
	const TCHAR* CineIntroReason = TEXT("BossIntro");
}

USLCinematicSubsystem* USLCinematicSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<USLCinematicSubsystem>() : nullptr;
}

float USLCinematicSubsystem::RealTime() const
{
	return GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
}

void USLCinematicSubsystem::ShowBanner(const FText& Title, const FText& Subtitle, float Duration)
{
	BannerTitle = Title;
	BannerSubtitle = Subtitle;
	BannerStart = RealTime();
	BannerLength = FMath::Max(Duration, 0.1f);
}

bool USLCinematicSubsystem::GetBanner(FText& OutTitle, FText& OutSubtitle, float& OutAlpha) const
{
	OutAlpha = SLCinematics::BannerAlpha(RealTime() - BannerStart, BannerLength, GetDefault<USLPresentationSettings>()->BannerFadeTime);
	if (OutAlpha <= 0.f) return false;
	OutTitle = BannerTitle;
	OutSubtitle = BannerSubtitle;
	return true;
}

// ---------------------------------------------------------------------------
// Giriş sahnesi
// ---------------------------------------------------------------------------

bool USLCinematicSubsystem::PlayBossIntro(ASLEnemyCharacter* Boss, APawn* Player)
{
	if (!Boss || !Player || Boss->IsDead() || !Boss->GetIntroMontage() || bIntroPlaying || IntroDone.Contains(Boss)) return false;
	const USLPresentationSettings* Settings = GetDefault<USLPresentationSettings>();
	UWorld* World = GetWorld();
	IntroDone.Add(Boss);
	bIntroPlaying = true;
	IntroStart = World->GetTimeSeconds();
	IntroBoss = Boss;
	IntroPlayer = Player;

	// Boss oyuncuya döner, yapay zekâ bekler, kılıcını çeker
	FVector ToPlayer = Player->GetActorLocation() - Boss->GetActorLocation();
	ToPlayer.Z = 0.f;
	if (!ToPlayer.IsNearlyZero()) Boss->SetActorRotation(ToPlayer.Rotation());
	if (AAIController* AI = Cast<AAIController>(Boss->GetController()))
	{
		AI->StopMovement();
		if (UBrainComponent* Logic = AI->GetBrainComponent()) Logic->PauseLogic(CineIntroReason);
	}
	if (USLEnemyBrainComponent* Brain = Boss->GetBrain()) Brain->SetComponentTickEnabled(false);
	Boss->PlayAnimMontage(Boss->GetIntroMontage());
	if (USoundBase* Draw = SLFeedbackFX::LoadKept(Settings->IntroDrawSound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Draw, Boss->GetActorLocation());
	}

	// Kamera: bossun önünde, alçaktan, yavaşça yaklaşır
	SetPlayerFrozen(true);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACameraActor* Camera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, Params);
	if (Camera)
	{
		Camera->GetCameraComponent()->SetFieldOfView(Settings->IntroFieldOfView);
		Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
		IntroCamera = Camera;
		TickIntroCamera();
		if (APlayerController* PC = Cast<APlayerController>(Player->GetController()))
		{
			PC->SetViewTargetWithBlend(Camera, Settings->IntroBlendIn, VTBlend_Cubic);
		}
	}

	FTimerManager& Timers = World->GetTimerManager();
	Timers.SetTimer(IntroCameraTimer, FTimerDelegate::CreateUObject(this, &USLCinematicSubsystem::TickIntroCamera), CineCameraTick, true);
	Timers.SetTimer(IntroBannerTimer, FTimerDelegate::CreateUObject(this, &USLCinematicSubsystem::ShowIntroBanner),
		FMath::Max(Settings->IntroBannerDelay, 0.01f), false);
	Timers.SetTimer(IntroEndTimer, FTimerDelegate::CreateUObject(this, &USLCinematicSubsystem::EndIntro),
		FMath::Max(Settings->IntroDuration, 0.01f), false);
	return true;
}

void USLCinematicSubsystem::TickIntroCamera()
{
	const ASLEnemyCharacter* Boss = IntroBoss.Get();
	ACameraActor* Camera = IntroCamera.Get();
	if (!Boss || !Camera) return;
	const USLPresentationSettings* Settings = GetDefault<USLPresentationSettings>();
	const float Alpha = (GetWorld()->GetTimeSeconds() - IntroStart) / FMath::Max(Settings->IntroDuration, 0.1f);
	const FVector Feet = Boss->GetActorLocation() - FVector(0.f, 0.f, Boss->GetSimpleCollisionHalfHeight());
	const FVector Location = SLCinematics::IntroCameraLocation(Feet, Boss->GetActorForwardVector(), Settings->IntroCameraDistance,
		Settings->IntroCameraHeight, Settings->IntroCameraSideAngle, Settings->IntroPushIn, Alpha);
	const FVector LookAt = Feet + FVector(0.f, 0.f, Settings->IntroLookHeight);
	Camera->SetActorLocationAndRotation(Location, (LookAt - Location).Rotation());
}

void USLCinematicSubsystem::ShowIntroBanner()
{
	if (const ASLEnemyCharacter* Boss = IntroBoss.Get())
	{
		ShowBanner(Boss->GetBossName(), Boss->GetBossSubtitle(), GetDefault<USLPresentationSettings>()->BannerDuration);
	}
}

void USLCinematicSubsystem::EndIntro()
{
	const USLPresentationSettings* Settings = GetDefault<USLPresentationSettings>();
	GetWorld()->GetTimerManager().ClearTimer(IntroCameraTimer);
	bIntroPlaying = false;

	if (APawn* Player = IntroPlayer.Get())
	{
		if (APlayerController* PC = Cast<APlayerController>(Player->GetController()))
		{
			PC->SetViewTargetWithBlend(Player, Settings->IntroBlendOut, VTBlend_Cubic);
		}
	}
	SetPlayerFrozen(false);
	if (ACameraActor* Camera = IntroCamera.Get()) Camera->SetLifeSpan(Settings->IntroBlendOut + 0.2f);

	if (ASLEnemyCharacter* Boss = IntroBoss.Get())
	{
		if (AAIController* AI = Cast<AAIController>(Boss->GetController()))
		{
			if (UBrainComponent* Logic = AI->GetBrainComponent()) Logic->ResumeLogic(CineIntroReason);
		}
		if (USLEnemyBrainComponent* Brain = Boss->GetBrain())
		{
			Brain->SetComponentTickEnabled(!Boss->IsDead());
			Brain->NotifyEngaged();   // ilk saldırı girişten sonra sayılır
		}
	}
}

void USLCinematicSubsystem::SetPlayerFrozen(bool bFrozen)
{
	APawn* Player = IntroPlayer.Get();
	if (!Player) return;
	if (ACharacter* Character = Cast<ACharacter>(Player))
	{
		if (bFrozen) Character->GetCharacterMovement()->StopMovementImmediately();
	}
	APlayerController* PC = Cast<APlayerController>(Player->GetController());
	if (!PC) return;
	if (bFrozen) Player->DisableInput(PC);
	else Player->EnableInput(PC);
}

// ---------------------------------------------------------------------------
// Zafer
// ---------------------------------------------------------------------------

void USLCinematicSubsystem::PlayBossDefeat(ASLEnemyCharacter* Boss)
{
	if (!Boss) return;
	const USLPresentationSettings* Settings = GetDefault<USLPresentationSettings>();
	DefeatedBoss = Boss;
	const float Dilation = Settings->DefeatDilation;
	if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(this)) Moments->YieldSlowMotion();
	UGameplayStatics::SetGlobalTimeDilation(this, Dilation);

	// Zamanlayıcılar oyun zamanıyla sayar: gerçek süre için yavaşlamayla çarp
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.SetTimer(DefeatSlowTimer, FTimerDelegate::CreateUObject(this, &USLCinematicSubsystem::EndDefeatSlowMotion),
		FMath::Max(Settings->DefeatSlowTime * Dilation, 0.01f), false);
	Timers.SetTimer(DefeatBannerTimer, FTimerDelegate::CreateUObject(this, &USLCinematicSubsystem::ShowDefeatBanner),
		FMath::Max(Settings->DefeatBannerDelay * Dilation, 0.01f), false);
}

void USLCinematicSubsystem::ShowDefeatBanner()
{
	if (const ASLEnemyCharacter* Boss = DefeatedBoss.Get())
	{
		const USLPresentationSettings* Settings = GetDefault<USLPresentationSettings>();
		ShowBanner(Boss->GetBossName(), Settings->DefeatSubtitle, Settings->BannerDuration + 1.f);
	}
}

void USLCinematicSubsystem::EndDefeatSlowMotion()
{
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
}
