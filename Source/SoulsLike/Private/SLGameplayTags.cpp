#include "SLGameplayTags.h"

namespace SLGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG(State_Attacking, "State.Attacking");
	UE_DEFINE_GAMEPLAY_TAG(State_Dodging, "State.Dodging");
	UE_DEFINE_GAMEPLAY_TAG(State_Invulnerable, "State.Invulnerable");
	// Boss seri sonu savunmasız süre
	UE_DEFINE_GAMEPLAY_TAG(State_Opening, "State.Opening");
	// Boss faz geçişi oynuyor (dokunulmaz, meşgul)
	UE_DEFINE_GAMEPLAY_TAG(State_PhaseShift, "State.PhaseShift");
	// Ölümcül olmayan bitirici (boss) sürüyor: kurban yerinde kalır
	UE_DEFINE_GAMEPLAY_TAG(State_BeingExecuted, "State.BeingExecuted");
	UE_DEFINE_GAMEPLAY_TAG(Event_Boss_PhaseChange, "Event.Boss.PhaseChange");
	UE_DEFINE_GAMEPLAY_TAG(State_Window_Cancel, "State.Window.Cancel");
	UE_DEFINE_GAMEPLAY_TAG(State_Dead, "State.Dead");
	UE_DEFINE_GAMEPLAY_TAG(State_Blocking, "State.Blocking");
	UE_DEFINE_GAMEPLAY_TAG(State_Parrying, "State.Parrying");
	UE_DEFINE_GAMEPLAY_TAG(State_Staggered, "State.Staggered");
	UE_DEFINE_GAMEPLAY_TAG(State_Down, "State.Down");
	UE_DEFINE_GAMEPLAY_TAG(State_GuardRegenDelay, "State.GuardRegenDelay");
	UE_DEFINE_GAMEPLAY_TAG(State_Attack_Light_Windup, "State.Attack.Light.Windup");
	UE_DEFINE_GAMEPLAY_TAG(State_Attack_Heavy_Windup, "State.Attack.Heavy.Windup");
	UE_DEFINE_GAMEPLAY_TAG(State_Attack_Crushing, "State.Attack.Crushing");

	UE_DEFINE_GAMEPLAY_TAG(Ability_Attack, "Ability.Attack");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Dodge, "Ability.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Block, "Ability.Block");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Stagger, "Ability.Stagger");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Knockdown, "Ability.Knockdown");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Finisher, "Ability.Finisher");

	UE_DEFINE_GAMEPLAY_TAG(Event_Input_LightAttack, "Event.Input.LightAttack");
	UE_DEFINE_GAMEPLAY_TAG(Event_Input_HeavyAttack, "Event.Input.HeavyAttack");
	UE_DEFINE_GAMEPLAY_TAG(Event_Combo_Handoff, "Event.Combo.Handoff");
	UE_DEFINE_GAMEPLAY_TAG(Event_HitReact, "Event.HitReact");
	UE_DEFINE_GAMEPLAY_TAG(Event_Blocked, "Event.Blocked");
	UE_DEFINE_GAMEPLAY_TAG(Event_ParrySuccess, "Event.ParrySuccess");
	UE_DEFINE_GAMEPLAY_TAG(Event_Stagger, "Event.Stagger");
	UE_DEFINE_GAMEPLAY_TAG(Event_Attack_Flash, "Event.Attack.Flash");
	UE_DEFINE_GAMEPLAY_TAG(Event_Knockdown, "Event.Knockdown");
	UE_DEFINE_GAMEPLAY_TAG(Event_ParryCounter, "Event.ParryCounter");
	UE_DEFINE_GAMEPLAY_TAG(Event_EvadeSlash, "Event.EvadeSlash");
	UE_DEFINE_GAMEPLAY_TAG(Event_AirSlam_Land, "Event.AirSlam.Land");
	UE_DEFINE_GAMEPLAY_TAG(Event_Finisher, "Event.Finisher");
	UE_DEFINE_GAMEPLAY_TAG(Event_Input_BlockReleased, "Event.Input.BlockReleased");

	UE_DEFINE_GAMEPLAY_TAG(Data_Damage, "Data.Damage");
	
	UE_DEFINE_GAMEPLAY_TAG(State_HitReact, "State.HitReact");
	
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Hit, "GameplayCue.Hit");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Block, "GameplayCue.Block");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_GuardBreak, "GameplayCue.GuardBreak");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Parry, "GameplayCue.Parry");
	
}
