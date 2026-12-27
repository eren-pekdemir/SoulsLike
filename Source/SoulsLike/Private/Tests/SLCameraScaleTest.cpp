// Kamera daha yakın, karakterler daha büyük; düşman oyuncudan, boss düşmandan büyük (PBZ hissi).

#include "Camera/SLCameraRigComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	float CameraTestScaleOf(const TCHAR* ClassPath)
	{
		const UClass* Class = LoadClass<ACharacter>(nullptr, ClassPath);
		const ACharacter* Character = Class ? Class->GetDefaultObject<ACharacter>() : nullptr;
		return Character ? Character->GetCapsuleComponent()->GetRelativeScale3D().Z : 0.f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLCameraIsClose, "SoulsLike.Camera.Profile.CloserThanBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLCameraIsClose::RunTest(const FString& Parameters)
{
	const USLCameraRigComponent* Rig = GetDefault<USLCameraRigComponent>();
	TestTrue(TEXT("serbest kamera yakın"), Rig->GetExploreProfile().ArmLength <= 260.f);
	TestTrue(TEXT("serbest görüş dar"), Rig->GetExploreProfile().FieldOfView <= 80.f);
	TestTrue(TEXT("kilitli kamera yakın"), Rig->GetLockedProfile().ArmLength <= 320.f);
	TestTrue(TEXT("kilitli görüş dar"), Rig->GetLockedProfile().FieldOfView <= 76.f);
	TestTrue(TEXT("kilitliyken ikisi de sığsın diye biraz geride"),
		Rig->GetLockedProfile().ArmLength > Rig->GetExploreProfile().ArmLength);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLCharactersScaled, "SoulsLike.Camera.Content.EnemiesBiggerThanPlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLCharactersScaled::RunTest(const FString& Parameters)
{
	const float Player = CameraTestScaleOf(TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	const float Enemy = CameraTestScaleOf(TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy.BP_SLEnemy_C"));
	const float Bandit = CameraTestScaleOf(TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Bandit.BP_SLEnemy_Bandit_C"));
	const float Boss = CameraTestScaleOf(TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	TestTrue(*FString::Printf(TEXT("oyuncu biraz büyük (%.2f)"), Player), Player > 1.f);
	TestTrue(*FString::Printf(TEXT("düşman oyuncudan büyük (%.2f > %.2f)"), Enemy, Player), Enemy > Player);
	TestTrue(*FString::Printf(TEXT("haydut oyuncudan büyük (%.2f > %.2f)"), Bandit, Player), Bandit > Player);
	TestTrue(*FString::Printf(TEXT("boss düşmandan büyük (%.2f > %.2f)"), Boss, Enemy), Boss > Enemy);
	return true;
}

#endif
