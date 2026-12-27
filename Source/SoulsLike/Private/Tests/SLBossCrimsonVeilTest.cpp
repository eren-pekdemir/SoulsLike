// Amara, Sword Saint of the Crimson Veil: adı, kıyafetindeki kızıl çizgiler, faz 2'de yanan kılıç.

#include "Abilities/SLPhaseShiftAbility.h"
#include "AI/SLBossPhaseComponent.h"
#include "Characters/SLEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLCrimsonVeilTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const TCHAR* BossPath = TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C");
	const FName LineGlow(TEXT("LineGlow"));

	float ClothLineGlow(const USkeletalMeshComponent* Mesh)
	{
		// Kumaş yuvası (M_clo10)
		const UMaterialInterface* Material = Mesh ? Mesh->GetMaterial(3) : nullptr;
		float Value = -1.f;
		if (Material) Material->GetScalarParameterValue(FHashedMaterialParameterInfo(LineGlow), Value);
		return Value;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLCrimsonVeilContent, "SoulsLike.Boss.Content.CrimsonVeilIdentity", SLCrimsonVeilTest::Flags)
bool FSLCrimsonVeilContent::RunTest(const FString& Parameters)
{
	using namespace SLCrimsonVeilTest;
	const UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, BossPath);
	const ASLEnemyCharacter* Boss = BossClass ? BossClass->GetDefaultObject<ASLEnemyCharacter>() : nullptr;
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	TestEqual(TEXT("adı"), Boss->GetBossName().ToString(), FString(TEXT("Amara, Sword Saint of the Crimson Veil")));

	// Kıyafet, etek, pantolon: işlemelerin üstünde parlayan kızıl çizgiler (metal parçalar hariç)
	for (const TCHAR* Name : { TEXT("MI_Guard_Clo_Red"), TEXT("MI_Guard_Skirt_Red"), TEXT("MI_Guard_Pants_Red") })
	{
		const UMaterialInterface* MI = LoadObject<UMaterialInterface>(nullptr,
			*FString::Printf(TEXT("/Game/SoulsLike/Enemies/Materials/%s.%s"), Name, Name));
		if (!TestNotNull(Name, MI)) continue;
		float Glow = 0.f;
		TestTrue(*FString::Printf(TEXT("%s çizgi parlaklığı var"), Name),
			MI->GetScalarParameterValue(FHashedMaterialParameterInfo(LineGlow), Glow) && Glow > 0.f);
	}

	UClass* ShiftClass = LoadClass<USLPhaseShiftAbility>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_PhaseShift.GA_Boss_PhaseShift_C"));
	const USLPhaseShiftAbility* Shift = ShiftClass ? ShiftClass->GetDefaultObject<USLPhaseShiftAbility>() : nullptr;
	if (!TestNotNull(TEXT("GA_Boss_PhaseShift"), Shift)) return false;
	TestTrue(TEXT("kılıç parıltısı seçili"), Shift->HasBladeEffect());
	TestFalse(TEXT("parçacık alevi yok (beğenilmedi)"), Shift->HasBladeParticles());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLCrimsonVeilShift, "SoulsLike.Boss.Phase.ShiftIgnitesBladeAndLines", SLCrimsonVeilTest::Flags)
bool FSLCrimsonVeilShift::RunTest(const FString& Parameters)
{
	using namespace SLCrimsonVeilTest;
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, BossPath);
	ASLEnemyCharacter* Boss = BossClass ? World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
	if (!TestNotNull(TEXT("boss"), Boss)) return false;
	if (!Boss->HasActorBegunPlay()) Boss->DispatchBeginPlay();
	USLBossPhaseComponent* Phase = Boss->FindComponentByClass<USLBossPhaseComponent>();
	if (!TestNotNull(TEXT("faz bileşeni"), Phase)) return false;

	const float Before = ClothLineGlow(Boss->GetMesh());
	Phase->ForcePhase2();
	World.Advance(0.1f, 1.f / 30.f);

	// Alevler bıçak boyunca yayılır (grafiksiz test dünyası Niagara oluşturmaz: yerleri doğrulanır)
	UClass* ShiftClass = LoadClass<USLPhaseShiftAbility>(nullptr,
		TEXT("/Game/SoulsLike/Enemies/EnemyAbility/GA_Boss_PhaseShift.GA_Boss_PhaseShift_C"));
	const USLPhaseShiftAbility* Shift = ShiftClass ? ShiftClass->GetDefaultObject<USLPhaseShiftAbility>() : nullptr;
	if (!TestNotNull(TEXT("GA_Boss_PhaseShift"), Shift)) return false;
	const TArray<FVector> Points = Shift->ComputeBladeFlamePoints(Boss);
	TestTrue(*FString::Printf(TEXT("kılıç boyunca alev noktası (%d)"), Points.Num()), Points.Num() >= 3);
	if (Points.Num() >= 2)
	{
		const float Spread = FVector::Dist(Points[0], Points.Last()) * Boss->GetWeaponMesh()->GetComponentScale().GetMax();
		TestTrue(*FString::Printf(TEXT("alevler bıçağa yayılır (%.0f cm)"), Spread), Spread > 30.f);
	}
	// Kılıç kızıl parıltıyla tutuşur (üst katman malzemesi), tutuşma anı malzemeye yazılır
	const UMaterialInterface* Overlay = Boss->GetWeaponMesh()->GetOverlayMaterial();
	if (TestNotNull(TEXT("kılıçta parıltı katmanı"), Overlay))
	{
		float IgniteTime = -1.f;
		Overlay->GetScalarParameterValue(FHashedMaterialParameterInfo(USLPhaseShiftAbility::IgniteTimeParameter), IgniteTime);
		TestTrue(*FString::Printf(TEXT("tutuşma anı yazıldı (%.2f)"), IgniteTime), IgniteTime >= 0.f);
	}
	const float After = ClothLineGlow(Boss->GetMesh());
	TestTrue(*FString::Printf(TEXT("çizgiler parlar (%.1f -> %.1f)"), Before, After), After > Before && Before > 0.f);
	return true;
}

#endif
