# Swordsman boss: fixed attack colors, new skills, punish windows

Date: 2026-12-04. Status: draft, awaiting user approval.

## Intent

The Swordsman boss is the showcase fight of a portfolio souls-like (PBZ-inspired). The user wants
the boss's attacks to read clearly and reward skill:

- A **blue** attack means "parry me": a timely parry staggers the boss and opens a punish window.
- A **red** attack means "dodge me": a timely dodge (Space) puts the player behind the boss and an
  aerial slash flies into its back.
- Everything else is a **plain** attack: no color, blockable.

Today colors follow light/heavy (`PlayTelegraph(AttackType == Heavy)`), so every light combo glows blue
and every heavy one red; the user perceives this as random. The boss also stands around too much,
the block sometimes breaks under the flying swords, and some boss swings don't connect.

## Goals

1. Fixed color per attack, set by design, not by light/heavy:
   - Skill 6 (`AS_1Hand_Base_Skill_6`, 3.0 s): **blue**. Just before its final hit lands: a short
     global slow-mo and a blue flash on the blade.
   - Skill 9 (`AS_1Hand_Base_Skill_9`, 3.33 s): **blue**.
   - Skill 11 (`AS_1Hand_Base_Skill_11`, 2.83 s): **red**.
   - Skill 3 (existing `GA_Boss_AirSlam`, montage `AM_Boss_AirSlam`): **blue** when it follows the flying
     swords, **red** when used alone.
   - Normal light/heavy combos (`GA_Enemy_1H_Light`, `GA_Enemy_1H_Heavy`), Flurry, Iai: **no color**.
2. Blue + timely parry (player `State.Parrying`) → boss is staggered immediately (`BreakGuard` path,
   enemy `StaggerDuration` = 3 s today; tune to ~1.5–2 s if it feels long). Parrying a plain attack keeps
   today's behavior (guard drain, stagger only when the guard bar empties).
3. Red + timely dodge (existing `ASLPlayerCharacter::OnAttackEvaded`, which teleports behind the attacker)
   → an aerial slash wave spawns from the player and strikes the boss in the back.
4. Block works at any time. Plain attacks and flying swords never break the player's block. Only red
   attacks break it (GuardBroken). Red is never parryable.
5. The boss never idles: it keeps chaining skills, plain strings and Jump B retreats. Openings get short;
   the real punish windows come from the blue-parry stagger.
6. Boss swings that visibly don't connect get fixed.

## Non-goals

- No change to the player's own attacks or skills (that's the next project).
- No new animations; only the pack's 1H skill anims.
- No UI change beyond the existing glint/flash.

## Anti-goals

- Plain attacks must not glow. A glow on a plain combo defeats the whole readability point.
- A blue attack must not become unparryable because it's tagged heavy, and a red one must not be
  parryable because it's tagged light: color decides parry/break, not `AttackType`.
- The boss must not become a non-stop blender with no way in: blue parries must reliably open it up.

## Constraints

- UE 5.8 C++, GAS. Boss attacks are `USLMeleeAttackAbility` subclasses chained by `USLMoveSet` strings
  (`FSLAttackString` → `FSLStringLink`).
- Content (`Content/`) is a purchased pack and never committed. Content edits go through headless Python
  with the editor closed; C++ changes need a build with the editor closed.
- Tests: UE automation tests in `Source/SoulsLike/Private/Tests`, run via
  `.superpowers/sdd/2026-12-03-combat-sparks-sound/run-tests.sh`. Currently 82/82 green.

## Approaches

- **A. Color is a setting on the ability, overridable per move-set link (picked).** New enum
  `ESLAttackColor { None, Blue, Red }` as an `EditDefaultsOnly` property on `USLMeleeAttackAbility`
  (default `None`), plus an override on `FSLStringLink` (`Default` = use the ability's). The brain hands
  the link's override to the ability when it activates it. Simple, editable in the editor, and Skill 3 gets
  its two colors from the two strings it appears in.
- B. Color from an anim-notify window on each montage. Allows coloring part of a long skill, but Skill 3
  would need two montage copies and color would be tangled with timing. Rejected.
- C. Keep light/heavy and just retag abilities. Can't express "same skill, two colors" or "blue but heavy".
  Rejected.

The user picked A.

## Design

### Which hit carries the color (user's decision)

Only the **last hit** of a colored skill is blue/red. Earlier hits of the same skill are plain (no glow,
blockable, normal parry rules). Concretely: the color applies to the last `SLAnimNotifyState_WeaponTrace`
window of the ability's last step montage; every other window resolves as `None`. AirSlam has one hit
(the landing), so it is colored as a whole.

The glint is no longer shown at the start of a colored skill. It fires from a gameplay-event notify
(`Event.Attack.Flash`) placed just before the colored hit, on every colored montage. Skill 6 additionally
sets `bFlashSlowMo` on its ability, so its flash also plays the global slow-mo.

### Color

- `ESLAttackColor` lives with the attack types (e.g. `Combat/SLHitDirection.h` neighbor or a new small
  header). `USLMeleeAttackAbility` gets `AttackColor` plus a runtime `ColorOverride` that the brain sets
  before activation and that is cleared on `EndAbility`. `GetEffectiveColor()` returns the override if set.
- `bUnblockable` stays but is unused by the boss; red replaces it for the boss.
- `PlayTelegraph(ESLAttackColor Color, bool bFirstStep)`: `None` → no glint and no telegraph flash (the
  attack voice may still play); `Blue` → `GlintParryableColor`; `Red` → `GlintUnparryableColor` with the
  heavy glint scale. `SLAirSlamAbility` and `SLMeleeAttackAbility` call it with the effective color.
- `ResolveHit(Attacker, Type, Color)` replaces the bool:
  - Staggered + heavy → knockdown (unchanged).
  - `Red`: never parryable. If the target is blocking → `BreakGuard`, `GuardBroken`. Else `Hit`.
  - `Blue` or `None`: parryable from the front with `State.Parrying` (player) or `ParryChance` (enemy),
    **regardless of `AttackType`**. On a player's timed parry, the attacker gets
    `ReceiveParried(this, Color)`; with `Blue`, the enemy goes straight to `BreakGuard` (stagger),
    with `None`, today's guard drain.
  - Blocking a `None`/`Blue` attack: resources are still spent, but for the **player** it never breaks
    (clamp, return `Blocked`). Enemies keep their guard-bar break.
  - Flying swords (`SLFlyingSword::Strike`) pass `None`: always blockable, never break.

### Flash and Skill 6 slow-mo

- The melee ability listens for `Event.Attack.Flash` (sent by `SLAnimNotify_GameplayEvent` on the montage)
  and calls `PlayTelegraph(EffectiveColor, /*bFirstStep*/ true)`. If `bFlashSlowMo`, it also calls a new
  `USLCombatMomentSubsystem::PlayAttackFlashMoment(Source)`: global dilation ~0.4 for ~0.25 s (settings in
  `USLCombatFeelSettings`).
- The notify sits on the montage, so its timing is tweakable in the editor.

### New skills

- New ability BPs from `USLMeleeAttackAbility` (one step each, like `GA_Boss_Flurry`), with montages built
  by headless script in `/Game/SoulsLike/Enemies/Boss/`: `GA_Boss_Skill6` (Blue), `GA_Boss_Skill9` (Blue),
  `GA_Boss_Skill11` (Red). Each montage gets a motion-warp window and weapon-trace windows on the swing
  frames. Trace timing must be checked frame by frame on each anim.
- `GA_Boss_AirSlam` color: link override Blue in the "Ucan kiliclar" string; a new string
  "Tek AirSlam" with override Red. AirSlam must work without the swords having been summoned (its glow
  clear is already safe).
- Added to `StartupAbilities` of the Swordsman and to `DA_MoveSet_Swordsman` strings that mix them with
  plain links, e.g. "Hafif x3 → Skill6", "Skill9 → Hafif x2", "Skill11" (mid range), "Tek AirSlam".

### Never idle

- Lower every string's `OpeningTime` to ~0.3 s and `Phase2OpeningScale` stays. `RetreatChance` ~0.4 on
  plain strings so Jump B mixes in.
- The brain must never stand still more than ~0.6 s while the player is within 1500 cm and the boss isn't
  staggered/reacting: if no string is ready in range, it approaches or picks a gap closer (Iai/AirSlam
  solo). The builder confirms where today's standing time comes from (opening, cooldowns, `NextAttackTime`)
  and shortens it.

### Red dodge slash

- `OnAttackEvaded(Attacker)` checks the attacker's active melee ability color. If `Red`, after the
  teleport it spawns a new `ASLSlashWave` actor: starts ~150 cm above the player, flies toward the
  boss's back at ~2500 cm/s, plays `NS_Holy_Slash` (or another slash from `Hack_And_Slash_FX`, chosen in
  the editor via a soft pointer in `USLCombatFeelSettings`), hits the boss once for `SlashWaveDamage`
  (setting, start at 60) as an unblockable back hit with a hit react, then plays its impact FX and dies.
  Lifetime cap 1 s.

### Missing hits

- All boss attack montages already have `SLAnimNotifyState_WeaponTrace` windows; nothing is missing
  outright. Likely causes: trace window not covering the real swing frames, motion warp stopping short,
  or blade length/radius too small.
- Add a console variable `sl.DebugWeaponTrace 1` that draws the blade sweep and logs "window opened /
  closed / hit X" per montage. The user plays, names the swings that miss; the builder fixes the windows
  (headless) or the reach. This part needs one playtest round with the user.

## Calls made by the designer (not discussed with the user; check these)

- Color only exists where set. Abilities with `None` keep today's rule for everyone (heavy = not
  parryable, blockable); only the glow goes away. Regular enemies and the player's own attacks are
  otherwise unchanged; an enemy's `ParryChance` follows the same `None` rule as today.
- Blue parry → `BreakGuard` on the boss: guard bar refills (as today), stagger window opens
  (`StaggerDuration`, tune to 1.5–2 s). It does not override a phase transition in progress. The player's
  parry counter (`bGrantsParryCounter`) still applies if that ability has it.
- Slash wave hit: damage plus a hit react that cancels the boss's current attack ability (string ends,
  brain resumes after the react). It is a reward, not a full stagger.
- Player block against `None`/`Blue` never breaks, even at zero stamina/focus; it still pushes back.

## Left to the builder

- Exact notify times on the new montages and on Skill 6's flash.
- Exact stagger duration, slow-mo values, slash speed and damage (defaults above; all settings).
- String composition and weights in `DA_MoveSet_Swordsman`, within the rules above.
