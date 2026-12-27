# Combat sparks and sound, pass 1 (design)

Date: 2026-12-03 · Status: approved · Size: small-to-medium change
Pass 2 (boss music from IDA_Music_Pack) is a separate design.

## Why
Compared to Phantom Blade Zero, the user finds the fight visually and audibly thin: sparks are
small, a parry sounds like a block, nobody grunts, and the boss's heavy attacks have no weight.
The user added Fab packs today (InfinityBladeEffects, RPGEffects, FXVarietyPack, Paragon
Kwang/Greystone/Countess/Shinbi, HumanVocalizations, FootstepsMiniPack, IDA_Music_Pack); this
pass uses them together with what the project already had (METALLIC, TrailPack,
Hack_And_Slash_FX, Realistic_Starter_VFX_Pack_Vol2).

## What exists today
- Hit: GCN_Hit (blood P_Blood_Splat_Cone + SC_HitArmor + SC_HitFlesh) and code
  `PlayHitImpact` (setting HitImpactEffect = NS_SpeedHit, Niagara only).
- Block: GCN_Block (P_Sparks_B + SC_Block).
- Parry: GCN_Parry (P_Sparks_C + SC_Block) and code `PlayParryFeedback` (ParrySpark =
  NS_Strong_Spark at 0.7, ParrySound = SC_Parry).
- Voices: `USLCombatComponent::PlayVoice` (enemies only) from global settings
  Attack/Pain/DeathVoiceSounds, which are empty, so no one makes a sound.
- METALLIC's 25 clangs are unused.

## Goals
1. **Parry reads as the big moment:** a larger spark burst, a shockwave ring, and a bright,
   solid metal ring layered on the current parry sound.
2. **Block reads as smaller:** the current spark plus a dull metal clang (different METALLIC
   picks from the parry), so block and parry differ by ear and eye.
3. **Hits land harder:** a sword-impact flash (Paragon) on top of the existing blood.
4. **Boss heavy attacks have weight:** when a boss heavy attack makes contact (hit, block or
   parry), a ground impact/crack at the defender's feet.
5. **The boss has a voice:** attack efforts, pain, death. Regular enemies get a different,
   plainer voice so the boss stands out.
6. **Iai looks dangerous:** GA_Boss_Iai's skill slash becomes a red slash effect.

## Non-goals
- Music (pass 2), footsteps (needs per-animation notifies; later), player voice.
- Editing the GCN Blueprint graphs: new layers are added from code via settings, so every
  pick stays swappable in Project Settings.

## Approach
One way fits: new layers come from `USLCombatFeelSettings` and code, existing cues stay.
Editing GCN graphs headlessly is fragile, and moving the cues fully into code would throw away
working content for no gain.

## Design
- **Effect type:** effect settings that gain new picks accept any effect asset
  (`TSoftObjectPtr<UFXSystemAsset>`, Niagara or Cascade), because most good sparks in the new
  packs are Cascade. One small helper spawns either kind at a location/rotation/scale.
- **New settings** (Combat Feel, all config):
  `ParryRingEffect` + scale, `ParryClangSounds` (array; a random one per parry, not the same
  twice), `BlockClangSounds` (array), `HitImpactEffect` widened to any effect,
  `BossHeavyGroundEffect` + scale. `ParrySpark` widened to any effect; scale raised.
- **Voice sets:** a small data asset `USLVoiceSet` (Attack, Pain, Death arrays). An enemy's
  combat component may point to one; if empty it falls back to the global settings.
  The boss (BP_SLEnemy_Swordsman) gets `DA_Voice_Boss` (Paragon Greystone efforts, pain, death);
  the global settings get HumanVocalizations male effort / pain / death for other enemies.
- **Starting picks (my call, chosen by name; the user judges in game and swaps in settings):**
  parry ring `FXVarietyPack P_ky_shotShockwave`; parry spark `InfinityBladeEffects
  P_ImpactSpark`; hit impact `ParagonKwang P_Kwang_Sword_Impact`; boss heavy ground
  `RPGEffects NS_Warrior_HeavyImpact`; Iai slash `Hack_And_Slash_FX NS_Demon_Slash`;
  METALLIC: three for parry, three for block, split after listening isn't possible here, so
  split by number and flagged for the user to audition.

## Left to the builder
- Exact METALLIC/voice cue picks within the sets above, the scales, and how the "not the same
  twice" choice is shared with the existing swing-sound picker.
- Where the boss-heavy ground effect hooks in (the attack ability already knows attack type,
  attacker and result).
