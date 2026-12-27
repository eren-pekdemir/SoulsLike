// Yağmur aktörü: damlalar düşer ve kameranın çevresindeki kutuda kalır

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Environment/SLRainActor.h"
#include "SLTestWorld.h"

namespace SLRainTestHelpers
{
	constexpr EAutomationTestFlags RainTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	bool AllDropsInBox(const ASLRainActor* Rain, const FVector& Center)
	{
		for (int32 i = 0; i < Rain->GetDropCount(); ++i)
		{
			const FVector P = Rain->GetDropLocation(i);
			if (FMath::Abs(P.X - Center.X) > Rain->Radius + 1.f || FMath::Abs(P.Y - Center.Y) > Rain->Radius + 1.f) return false;
			if (FMath::Abs(P.Z - Center.Z) > Rain->Height * 0.5f + 1.f) return false;
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLRainFallsAroundCamera, "SoulsLike.Environment.RainFallsAroundCamera",
	SLRainTestHelpers::RainTestFlags)
bool FSLRainFallsAroundCamera::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	ASLRainActor* Rain = World.Get()->SpawnActor<ASLRainActor>();
	if (!TestNotNull(TEXT("yağmur çıktı"), Rain)) return false;
	Rain->DropCount = 300;

	const FVector Center(0.f, 0.f, 200.f);
	Rain->StepRain(0.f, Center);
	TestEqual(TEXT("istenen sayıda damla"), Rain->GetDropCount(), 300);
	TestTrue(TEXT("damlalar kameranın çevresinde"), SLRainTestHelpers::AllDropsInBox(Rain, Center));

	// Kısa bir anda damlaların çoğu aşağı iner (en alttakiler tepeye sarılabilir)
	TArray<float> Before;
	for (int32 i = 0; i < Rain->GetDropCount(); ++i) Before.Add(Rain->GetDropLocation(i).Z);
	Rain->StepRain(0.02f, Center);
	int32 Fell = 0;
	for (int32 i = 0; i < Rain->GetDropCount(); ++i)
	{
		if (Rain->GetDropLocation(i).Z < Before[i]) ++Fell;
	}
	TestTrue(TEXT("damlalar düşer"), Fell >= 280);

	// Oyuncu uzağa gidince yağmur da peşinden gelir
	const FVector Far(6000.f, -4000.f, 500.f);
	Rain->StepRain(0.02f, Far);
	TestTrue(TEXT("yağmur oyuncuyu izler"), SLRainTestHelpers::AllDropsInBox(Rain, Far));
	return true;
}

#endif
