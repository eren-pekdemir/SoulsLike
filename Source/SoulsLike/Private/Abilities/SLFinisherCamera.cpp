// Bitirici kamerası ve ağır çekim (SL.FinisherCam.Capture komutu dahil).
// SLFinisherAbility sınıfının parçası; çekirdek SLFinisherAbility.cpp'de.

#include "Abilities/SLFinisherAbility.h"

#include "Animation/AnimMontage.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "Combat/SLCombatMomentSubsystem.h"
#include "Engine/DebugCameraController.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "SoulsLike.h"
#include "TimerManager.h"

FVector USLFinisherAbility::ComputeShotLocation(const FVector& Focus, const FVector& VictimToAttacker, float Sign,
	float Distance, float Height, float BehindAngle)
{
	const FVector Line = VictimToAttacker.GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(Line, FVector::UpVector).GetSafeNormal();
	// Yandan bakıştan saldıranın arkasına doğru dön: kamera onun omzunun üstünden kurbanı görür
	const float Angle = FMath::DegreesToRadians(BehindAngle);
	const FVector Dir = Side * (Sign * FMath::Cos(Angle)) + Line * FMath::Sin(Angle);
	return Focus + Dir * Distance + FVector(0.f, 0.f, Height);
}

FVector USLFinisherAbility::PushInLocation(const FVector& Start, const FVector& Focus, float PushIn, float Alpha)
{
	const FVector ToFocus = Focus - Start;
	const float Step = FMath::Min(PushIn * FMath::Clamp(Alpha, 0.f, 1.f), static_cast<float>(ToFocus.Size()));
	return Start + ToFocus.GetSafeNormal() * Step;
}

FTransform USLFinisherAbility::CustomCameraTransform(const FTransform& Attacker, const FVector& LocalCamera,
	const FVector& LocalLookAt)
{
	// Ölçek yok sayılır: değerler hep santim
	const FTransform Frame(Attacker.GetRotation(), Attacker.GetLocation());
	const FVector Location = Frame.TransformPosition(LocalCamera);
	const FVector LookAt = Frame.TransformPosition(LocalLookAt);
	const FVector ToLook = LookAt - Location;
	return FTransform(ToLook.IsNearlyZero() ? Attacker.Rotator() : ToLook.Rotation(), Location);
}

void USLFinisherAbility::CameraToLocal(const FTransform& Attacker, const FTransform& Camera, float LookDistance,
	FVector& OutLocalCamera, FVector& OutLocalLookAt)
{
	const FTransform Frame(Attacker.GetRotation(), Attacker.GetLocation());
	OutLocalCamera = Frame.InverseTransformPosition(Camera.GetLocation());
	OutLocalLookAt = Frame.InverseTransformPosition(Camera.GetLocation() + Camera.GetRotation().GetForwardVector() * LookDistance);
}

namespace SLFinisherCameraCapture
{
	// Oyunda: konsola "ToggleDebugCamera" yaz, serbest kamerayı istediğin yere götür (F8 değil: o editör kamerası), "SL.FinisherCam.Capture" yaz.
	// O anki görüş, oyuncuya göre yerel değerlere çevrilip ekrana ve loga yazılır: GA_Finisher girişine kopyala.
	void Capture(UWorld* World)
	{
		if (!World) return;
		// "ToggleDebugCamera" açıksa serbest kameranın görüşü; oyuncu asıl denetleyicinin karakteri
		APlayerController* ViewPC = nullptr;
		const APawn* Player = nullptr;
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (ADebugCameraController* Debug = Cast<ADebugCameraController>(It->Get()))
			{
				ViewPC = Debug;
				Player = Debug->OriginalControllerRef ? Debug->OriginalControllerRef->GetPawn() : nullptr;
				break;
			}
		}
		if (!ViewPC)
		{
			ViewPC = World->GetFirstPlayerController();
			Player = ViewPC ? ViewPC->GetPawn() : nullptr;
		}
		if (!ViewPC || !Player)
		{
			UE_LOG(LogSoulsLike, Warning, TEXT("SL.FinisherCam.Capture: oyuncu bulunamadı (oyun çalışıyor mu?)"));
			return;
		}
		FVector ViewLocation;
		FRotator ViewRotation;
		ViewPC->GetPlayerViewPoint(ViewLocation, ViewRotation);
		// Bakış uzaklığı: en yakın düşmana olan uzaklık (yoksa 150 cm)
		float LookDistance = 150.f;
		float Best = TNumericLimits<float>::Max();
		for (TActorIterator<ASLEnemyCharacter> It(World); It; ++It)
		{
			if (It->IsDead()) continue;
			const float D = FVector::Dist(It->GetActorLocation(), Player->GetActorLocation());
			if (D < Best) { Best = D; LookDistance = FVector::Dist(It->GetActorLocation(), ViewLocation); }
		}
		FVector LocalCamera, LocalLookAt;
		USLFinisherAbility::CameraToLocal(Player->GetActorTransform(), FTransform(ViewRotation, ViewLocation), LookDistance,
			LocalCamera, LocalLookAt);
		const FString Line = FString::Printf(TEXT("Finisher kamera: CameraLocation=(X=%.0f,Y=%.0f,Z=%.0f) CameraLookAt=(X=%.0f,Y=%.0f,Z=%.0f)"),
			LocalCamera.X, LocalCamera.Y, LocalCamera.Z, LocalLookAt.X, LocalLookAt.Y, LocalLookAt.Z);
		UE_LOG(LogSoulsLike, Display, TEXT("%s"), *Line);
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Cyan, Line);
	}

	FAutoConsoleCommandWithWorld CaptureCommand(TEXT("SL.FinisherCam.Capture"),
		TEXT("O anki kamerayı oyuncuya göre fatal attack kamera değerlerine çevirip yazar"),
		FConsoleCommandWithWorldDelegate::CreateStatic(&Capture));
}

FTransform USLFinisherAbility::ComputeCameraTransform(const AActor* Attacker, const AActor* Victim) const
{
	// Hizalama bittiğindeki konumlara göre: kurban yerinde, saldıran kurbanın önünde
	const FVector VictimLoc = Victim->GetActorLocation();
	const FVector AttackerLoc = AlignState.AttackerTo.GetLocation();
	const FVector Line = (AttackerLoc - VictimLoc).GetSafeNormal2D();

	FVector Focus = FMath::Lerp(VictimLoc, AttackerLoc, 0.5f + 0.5f * CameraTowardAttacker);
	Focus.Z = AttackerLoc.Z;

	UWorld* World = Attacker->GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FinisherCamera), false, Attacker);
	Params.AddIgnoredActor(Victim);

	// İki yandan duvarı olmayanı seç; ikisi de kapalıysa engele en uzak olanı
	FVector BestLocation = ComputeShotLocation(Focus, Line, 1.f, CameraDistance, CameraHeight, CameraBehindAngle);
	float BestClearance = -1.f;
	for (const float Sign : { 1.f, -1.f })
	{
		FVector Candidate = ComputeShotLocation(Focus, Line, Sign, CameraDistance, CameraHeight, CameraBehindAngle);
		float Clearance = CameraDistance;
		FHitResult Hit;
		if (World->SweepSingleByChannel(Hit, Focus, Candidate, FQuat::Identity, ECC_Camera,
			FCollisionShape::MakeSphere(12.f), Params))
		{
			Clearance = Hit.Distance;
			Candidate = Hit.Location;
		}
		if (Clearance > BestClearance)
		{
			BestClearance = Clearance;
			BestLocation = Candidate;
		}
	}

	// Alçaktan biraz yukarı bakış: darbe büyük görünsün
	return FTransform((Focus + FVector(0.f, 0.f, 15.f) - BestLocation).Rotation(), BestLocation);
}

void USLFinisherAbility::BeginCinematic(AActor* Attacker, AActor* Victim, const FSLFinisherEntry& Entry, bool bSlowMotion)
{
	APlayerController* PC = Cast<APlayerController>(Attacker->GetInstigatorController());
	if (!PC) return;   // yapay zekâ bitirici yaparsa kamera ve ağır çekim yok

	// Bitirici sırasında oyuncu kaydırmasın, kamerayı çevirmesin
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	bInputLocked = true;

	if (bUseCinematicCamera)
	{
		// Elle ayarlı kamera (girişte bCustomCamera) ya da otomatik yandan çekim
		const bool bCustom = Entry.bCustomCamera;
		const FTransform CamTransform = bCustom
			? CustomCameraTransform(AlignState.AttackerTo, Entry.CameraLocation, Entry.CameraLookAt)
			: ComputeCameraTransform(Attacker, Victim);
		ActivePushIn = bCustom ? Entry.CameraPushIn : CameraPushIn;
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ACameraActor* Cam = Attacker->GetWorld()->SpawnActor<ACameraActor>(
			CamTransform.GetLocation(), CamTransform.Rotator(), SpawnParams))
		{
			Cam->GetCameraComponent()->SetFieldOfView(bCustom ? Entry.CameraFOV : CameraFOV);
			Cam->GetCameraComponent()->bConstrainAspectRatio = false;
			PC->SetViewTargetWithBlend(Cam, CameraBlendIn, VTBlend_Cubic);
			CinematicCamera = Cam;

			if (ActivePushIn > 0.f)
			{
				CameraPushStart = CamTransform.GetLocation();
				CameraPushFocus = bCustom
					? FTransform(AlignState.AttackerTo.GetRotation(), AlignState.AttackerTo.GetLocation()).TransformPosition(Entry.CameraLookAt)
					: FMath::Lerp(Victim->GetActorLocation(), AlignState.AttackerTo.GetLocation(), 0.5f);
				CameraPushStartTime = Attacker->GetWorld()->GetTimeSeconds();
				CameraPushDuration = FMath::Max(Entry.AttackerMontage ? Entry.AttackerMontage->GetPlayLength() : 1.f, 0.1f);
				Attacker->GetWorldTimerManager().SetTimer(CameraPushTimer,
					FTimerDelegate::CreateUObject(this, &USLFinisherAbility::UpdateCameraPush), 1.f / 60.f, true);
			}
		}
	}

	if (bSlowMotion && SlowMotionDilation < 1.f)
	{
		Attacker->GetWorldTimerManager().SetTimer(SlowMotionStartTimer,
			FTimerDelegate::CreateUObject(this, &USLFinisherAbility::StartSlowMotion),
			FMath::Max(Entry.ImpactTime, 0.01f), false);
	}
}

void USLFinisherAbility::UpdateCameraPush()
{
	ACameraActor* Cam = CinematicCamera.Get();
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Cam || !Avatar)
	{
		if (Avatar) Avatar->GetWorldTimerManager().ClearTimer(CameraPushTimer);
		return;
	}
	const float Alpha = (Avatar->GetWorld()->GetTimeSeconds() - CameraPushStartTime) / CameraPushDuration;
	// Yavaşlayarak süzülür
	Cam->SetActorLocation(PushInLocation(CameraPushStart, CameraPushFocus, ActivePushIn,
		FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Alpha, 0.f, 1.f), 2.f)));
}

void USLFinisherAbility::StartSlowMotion()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar) return;

	if (USLCombatMomentSubsystem* Moments = USLCombatMomentSubsystem::Get(Avatar)) Moments->YieldSlowMotion();
	// Zafer ağır çekimi başladıysa (bu bitirici bossu öldürdü) onu bozma
	if (!FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(Avatar), 1.f)) return;
	UGameplayStatics::SetGlobalTimeDilation(Avatar, SlowMotionDilation);
	// Zamanlayıcı yavaşlamış zamanda sayar: gerçek süreyi korumak için ölçekle
	Avatar->GetWorldTimerManager().SetTimer(SlowMotionStopTimer,
		FTimerDelegate::CreateUObject(this, &USLFinisherAbility::StopSlowMotion),
		FMath::Max(SlowMotionDuration * SlowMotionDilation, 0.01f), false);
}

void USLFinisherAbility::StopSlowMotion()
{
	if (AActor* Avatar = GetAvatarActorFromActorInfo())
	{
		Avatar->GetWorldTimerManager().ClearTimer(SlowMotionStopTimer);
		// Arada zafer ağır çekimi devraldıysa süresini o bitirir
		if (FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(Avatar), SlowMotionDilation))
		{
			UGameplayStatics::SetGlobalTimeDilation(Avatar, 1.f);
		}
	}
}

void USLFinisherAbility::EndCinematic()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar) return;

	FTimerManager& Timers = Avatar->GetWorldTimerManager();
	Timers.ClearTimer(SlowMotionStartTimer);
	Timers.ClearTimer(CameraPushTimer);
	if (Timers.IsTimerActive(SlowMotionStopTimer))
	{
		StopSlowMotion();
	}

	APlayerController* PC = Cast<APlayerController>(Avatar->GetInstigatorController());
	if (PC && bInputLocked)
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
	}
	bInputLocked = false;

	if (ACameraActor* Cam = CinematicCamera.Get())
	{
		if (PC)
		{
			PC->SetViewTargetWithBlend(Avatar, CameraBlendOut, VTBlend_Cubic);
		}
		Cam->SetLifeSpan(CameraBlendOut + 0.1f);   // geri geçiş bitince kendini yok etsin
	}
	CinematicCamera.Reset();
}
