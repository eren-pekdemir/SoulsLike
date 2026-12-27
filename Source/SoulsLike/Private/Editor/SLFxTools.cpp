// Fill out your copyright notice in the Description page of Project Settings.

#include "Editor/SLFxTools.h"

#include "Particles/ParticleEmitter.h"
#include "Particles/ParticleLODLevel.h"
#include "Particles/ParticleModuleRequired.h"
#include "Particles/ParticleSystem.h"

int32 USLFxTools::MakeParticleOneShot(UParticleSystem* System)
{
#if WITH_EDITOR
	if (!System) return 0;
	System->Modify();
	int32 Changed = 0;
	for (UParticleEmitter* Emitter : System->Emitters)
	{
		if (!Emitter) continue;
		for (UParticleLODLevel* LOD : Emitter->LODLevels)
		{
			UParticleModuleRequired* Required = LOD ? LOD->RequiredModule.Get() : nullptr;
			if (!Required || Required->EmitterLoops != 0) continue;
			Required->Modify();
			Required->EmitterLoops = 1;
			++Changed;
		}
	}
	if (Changed > 0)
	{
		System->PostEditChange();
		System->MarkPackageDirty();
	}
	return Changed;
#else
	return 0;
#endif
}
