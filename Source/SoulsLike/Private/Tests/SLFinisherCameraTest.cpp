// Fatal attack kamerası elle ayarlanabilir: konum ve bakış noktası saldırana göre (ileri X, sağ Y, yukarı Z).

#include "Abilities/SLFinisherAbility.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFinisherCustomCamera, "SoulsLike.Combat.Finisher.CustomCameraFollowsAttacker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFinisherCustomCamera::RunTest(const FString& Parameters)
{
	// Saldıran (100,0,0)'da +Y'ye bakıyor: yerel ileri = dünya +Y, yerel sağ = dünya -X
	const FTransform Attacker(FRotator(0.f, 90.f, 0.f), FVector(100.f, 0.f, 0.f));
	const FTransform Cam = USLFinisherAbility::CustomCameraTransform(Attacker, FVector(0.f, 200.f, 50.f), FVector(100.f, 0.f, 50.f));
	TestTrue(*FString::Printf(TEXT("kamera saldıranın sağında (%s)"), *Cam.GetLocation().ToCompactString()),
		Cam.GetLocation().Equals(FVector(-100.f, 0.f, 50.f), 0.1));
	const FVector Look = FVector(100.f, 100.f, 50.f) - Cam.GetLocation();
	TestTrue(TEXT("bakış noktasına bakar"), Cam.GetRotation().GetForwardVector().Equals(Look.GetSafeNormal(), 1e-3));

	// Geri dönüş: saldırana göre yerel değerler aynı çıkar (oyunda yakalanan kamera girişe yazılabilsin)
	FVector LocalCam, LocalLook;
	USLFinisherAbility::CameraToLocal(Attacker, Cam, 100.f, LocalCam, LocalLook);
	TestTrue(TEXT("yerel konum"), LocalCam.Equals(FVector(0.f, 200.f, 50.f), 0.1));
	TestEqual(TEXT("bakış uzaklığında"), FVector::Dist(LocalLook, LocalCam), 100.0, 0.1);
	return true;
}

#endif
