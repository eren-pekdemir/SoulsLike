// Kılıç ağzının iki ucu "soket" olarak: eski (Cascade) kılıç izleri bu iki noktadan çizilir.

#include "Combat/SLBladeSocketComponent.h"
#include "Combat/SLEffectTheme.h"
#include "Characters/SLEnemyCharacter.h"
#include "Particles/ParticleSystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBladeSockets, "SoulsLike.Feedback.Trail.BladeSocketsFollowBlade",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBladeSockets::RunTest(const FString& Parameters)
{
	USLBladeSocketComponent* Sockets = NewObject<USLBladeSocketComponent>();
	Sockets->SetBladePoints(FVector(0, 0, 10), FVector(0, 0, 90));

	TestTrue(TEXT("koruma soketi var"), Sockets->DoesSocketExist(USLBladeSocketComponent::BladeStartSocket));
	TestTrue(TEXT("uç soketi var"), Sockets->DoesSocketExist(USLBladeSocketComponent::BladeEndSocket));
	TestFalse(TEXT("başka soket yok"), Sockets->DoesSocketExist(TEXT("Hand")));

	TestTrue(TEXT("koruma noktası yerel"), Sockets->GetSocketTransform(USLBladeSocketComponent::BladeStartSocket,
		RTS_Component).GetLocation().Equals(FVector(0, 0, 10)));

	// Bileşen dünyada taşınınca soket de taşınır
	Sockets->SetWorldLocation(FVector(100, 0, 0));
	TestTrue(TEXT("uç dünyada kılıçla birlikte"), Sockets->GetSocketTransform(USLBladeSocketComponent::BladeEndSocket,
		RTS_World).GetLocation().Equals(FVector(100, 0, 90)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLBossRedTrail, "SoulsLike.Feedback.Content.BossHasRedTrailAndImpact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLBossRedTrail::RunTest(const FString& Parameters)
{
	const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	const ASLEnemyCharacter* Boss = BossClass ? BossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
	const USLEffectTheme* Theme = Boss ? Boss->GetEffectTheme() : nullptr;
	if (!TestNotNull(TEXT("boss teması"), Theme)) return false;

	TestEqual(TEXT("kırmızı-siyah Countess kılıç izi"), Theme->CascadeSwingTrail.ToString(),
		FString(TEXT("/Game/ParagonCountess/FX/Particles/p_CountessMeleeTrail.p_CountessMeleeTrail")));
	TestNotNull(TEXT("iz yükleniyor"), Theme->CascadeSwingTrail.LoadSynchronous());
	TestEqual(TEXT("kırmızı yıldız vuruş"), Theme->HitImpactEffect.ToString(),
		FString(TEXT("/Game/ParagonCountess/FX/Particles/Abilities/Primary/FX/p_CountessImpact.p_CountessImpact")));
	TestNotNull(TEXT("vuruş yükleniyor"), Theme->HitImpactEffect.LoadSynchronous());
	return true;
}

#endif
