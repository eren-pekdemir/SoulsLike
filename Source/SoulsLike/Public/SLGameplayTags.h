// Projedeki bütün gameplay tag'leri tek yerde.
// Tag'i metin yerine bu sabitlerle kullan: yanlış yazılırsa derleme hatası verir.

#pragma once

#include "NativeGameplayTags.h"

namespace SLGameplayTags
{
	// Durumlar
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attacking);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dodging);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Opening);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_PhaseShift);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_BeingExecuted);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Boss_PhaseChange);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Window_Cancel);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Blocking);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Parrying);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Staggered);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Down);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_GuardRegenDelay);
	
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_HitReact);

	// Saldırı hazırlığı: montaj başından kılıç vurmaya başlayana kadar (yapay zekâ bunu "görür")
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attack_Light_Windup);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attack_Heavy_Windup);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attack_Crushing);   // block'lansa da savurur (havadan iniş)

	// Yetenek türleri
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Attack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Dodge);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Block);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Stagger);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Knockdown);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Finisher);

	// Olaylar
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Input_LightAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Input_HeavyAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Combo_Handoff);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_HitReact);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Blocked);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_ParrySuccess);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Stagger);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Attack_Flash);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Knockdown);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_ParryCounter);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_EvadeSlash);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_AirSlam_Land);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Finisher);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Input_BlockReleased);

	// Veri: hasar miktarını effect'e taşımak için (SetByCaller)
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
	
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Hit);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Block);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_GuardBreak);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Parry);
}
