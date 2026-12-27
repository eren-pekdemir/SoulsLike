#include "Combat/SLPresentationSettings.h"

#include "Sound/SoundBase.h"

USLPresentationSettings::USLPresentationSettings()
{
	IntroDrawSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(
		TEXT("/Game/RealisticSwordSoundEffects/Cues/Sword_Unsheathe/Sword_Unsheathe_2_Cue.Sword_Unsheathe_2_Cue")));
	AmbientMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(
		TEXT("/Game/IDA_Music_Pack/Cues/CUE_IDA_-_Low_Intensity_Loop_Cue.CUE_IDA_-_Low_Intensity_Loop_Cue")));
	for (int32 Index = 1; Index <= 5; ++Index)
	{
		const FString Path = FString::Printf(TEXT("/Game/FootstepsMiniPack/SoundWav/DirtRoad_Mono_0%d.DirtRoad_Mono_0%d"), Index, Index);
		FootstepSounds.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(Path)));
	}
	DefeatSubtitle = NSLOCTEXT("SoulsLike", "BossDefeated", "YENİLDİ");
}
