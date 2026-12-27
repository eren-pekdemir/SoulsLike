// Testler için geçici oyun dünyası: kurulur, aktör çıkarılır, ilerletilir, test bitince yıkılır.

#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

class FSLTestWorld
{
public:
	FSLTestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SLTestWorld"));
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
	}

	~FSLTestWorld()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}

	FSLTestWorld(const FSLTestWorld&) = delete;
	FSLTestWorld& operator=(const FSLTestWorld&) = delete;

	UWorld* Get() const { return World; }

	// Seconds kadar, Step adımlarla ilerlet (zamanlayıcılar ve tick'ler çalışır)
	void Advance(float Seconds, float Step = 1.f / 30.f) const
	{
		for (float T = 0.f; T < Seconds; T += Step)
		{
			++GFrameCounter;   // zamanlayıcılar karede bir kez ilerler
			World->Tick(LEVELTICK_All, Step);
		}
	}

private:
	UWorld* World = nullptr;
};

#endif
