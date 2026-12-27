// Boss müziği: parça çapraz geçişle değişir, aynı parça baştan başlamaz, ölünce susar.

#include "Combat/SLMusicSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Sound/SoundWave.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLMusicTestHelpers
{
	constexpr EAutomationTestFlags MusicTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLMusicSwitches, "SoulsLike.Combat.Music.TrackSwitching",
	SLMusicTestHelpers::MusicTestFlags)
bool FSLMusicSwitches::RunTest(const FString& Parameters)
{
	FSLTestWorld World;
	USLMusicSubsystem* Music = USLMusicSubsystem::Get(World.Get());
	if (!TestNotNull(TEXT("müzik alt sistemi"), Music)) return false;

	USoundWave* Phase1 = NewObject<USoundWave>();
	USoundWave* Phase2 = NewObject<USoundWave>();
	TestNull(TEXT("başta sessiz"), Music->GetCurrentTrack());

	Music->PlayTrack(Phase1);
	TestEqual(TEXT("faz 1 parçası"), Music->GetCurrentTrack(), static_cast<const USoundBase*>(Phase1));
	Music->PlayTrack(Phase1);
	TestEqual(TEXT("aynı parça sürer"), Music->GetCurrentTrack(), static_cast<const USoundBase*>(Phase1));
	Music->PlayTrack(nullptr);
	TestEqual(TEXT("boş parça bir şey değiştirmez"), Music->GetCurrentTrack(), static_cast<const USoundBase*>(Phase1));
	Music->PlayTrack(Phase2);
	TestEqual(TEXT("faz 2'ye geçer"), Music->GetCurrentTrack(), static_cast<const USoundBase*>(Phase2));

	Music->StopMusic();
	TestNull(TEXT("ölünce susar"), Music->GetCurrentTrack());
	return true;
}

#endif
