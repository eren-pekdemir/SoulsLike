# Flying Swords + Air Slam Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Give the Swordsman boss a Zuo Shang–style string, in this order:
1. Hop back if close.
2. Summon five red-black swords above his head.
3. Fire them one by one at the player.
4. Rise, pause with a blue glint, and dive.

A parried dive triggers an automatic player air counter that sends a slash at the boss.

**Architecture:** The skill is one boss `FSLAttackString` with two links:
- `USLFlyingSwordsAbility` (summon and fire), which spawns `ASLFlyingSword` projectiles.
- `USLAirSlamAbility` (rise, hover, dive), with flying movement mode during the montage.

Both abilities subclass `USLMeleeAttackAbility`, so the existing string runner, telegraph and parry rules apply unchanged.

Sword and slash projectiles resolve hits through `ASLCharacterBase::ResolveHit`, passing the projectile as the attacker. Hit direction and block facing then use the projectile's position, and the boss is not staggered when a single sword is parried.

A parried air slam sends `Event.ParryCounter` to the player. That event triggers `USLParryCounterAbility`, which plays the jump attack and fires an `ASLSlashProjectile`.

**Tech Stack:**
- UE 5.8 C++
- GAS
- StateTree (existing `FSLMeleeAttackTask`)
- Niagara and Cascade
- Automation tests (`EditorContext|EngineFilter`)
- Headless Python for content

**Spec:** `docs/superpowers/specs/2026-12-03-flying-swords-design.md`

## Global Constraints
- Sword count 5, launch interval 0.35 s, sword damage = 40 % of the boss's first light-attack step damage.
- Blocking a sword costs guard as usual. Parrying a sword is a normal parry for the player (focus, sound), but it does **not** stagger the boss.
- The string can be chosen at any range. The swords ability hops back first (`AM_Boss_RetreatHop`) when the target is closer than 800 cm. Cooldown is 20 s, phases 1 and 2.
- The hover lasts 0.25 s with a **blue** (parryable) telegraph, so the air slam is `ESLAttackType::Light` and not unblockable.
- Counter: automatic on a parried air slam. Slash damage = 1.5 × the player's first heavy-attack step damage. The boss stagger is the existing `ReceiveParried` stagger.
- Boss visuals use the red-black theme:
  - sword trail and shatter come from `DA_Effect_Boss`, i.e. `p_CountessMeleeTrail` and `p_CountessImpact`;
  - landing effect `p_CountessUlt_GroundImpactFX`.
- Player slash visual: `NS_Lightning_Slash` (blue-white). Impact: `NS_Lightning_Slash_Impact`.
- Swords fly straight (no homing after launch). Normal enemies do not get the skill.
- Headless content edits and builds only with the editor closed. Never commit `Content/`.

## Review Focus
1. **A sword reaches a dodging player.** It must pass through (no damage, no shatter), and `OnAttackEvaded` must fire. Tested in Task 2 (`ShouldPassThrough`).
2. **A sword hits the boss itself or another sword at spawn.** It must ignore its instigator and other swords. Tested in Task 2 (`ShouldPassThrough`, instigator case).
3. **The boss is staggered, killed or parried mid-hover.** Movement mode must return to walking, or the boss floats forever. Tested in Task 4 (`AirSlamRestoresWalking`, ability ended while flying).
4. **The swords ability is cancelled before all five swords launch.** Unlaunched swords must be destroyed, not left hovering. Tested in Task 3 (`CancelledSummonLeavesNoSwords`).
5. **The counter slash misses (boss moved).** It must expire after its lifetime and not hit the player. Tested in Task 5 (`SlashIgnoresInstigatorAndExpires`).

---

### Task 1: Pure rules

**Files:**
- Create: `Source/SoulsLike/Public/Combat/SLFlyingSwordRules.h`, `Source/SoulsLike/Private/Combat/SLFlyingSwordRules.cpp`
- Test: `Source/SoulsLike/Private/Tests/SLFlyingSwordsTest.cpp`

**Interfaces — Produces (namespace `SLFlyingSwordRules`, all `SOULSLIKE_API`):**
- `FVector ArcSlotOffset(int32 Index, int32 Count, float Radius, float Height)`. Actor-local offset of sword slot *Index*. Slots sit on an arc spanning −60°…+60° in the Y-Z plane. The formula is `(-30, Radius·sin a, Height + Radius·cos a)`. With `Count == 1` the angle is 0. The index is clamped.
- `float LaunchDelay(int32 Index, float SummonTime, float Interval)` = `SummonTime + Index·Interval`.
- `bool ShouldShatter(ESLHitResult Result)`: true for Blocked, GuardBroken and Parried; false for Hit and Knockdown.
- `bool ShouldPassThrough(const AActor* Other, const AActor* Instigator, bool bOtherIsSword, bool bOtherDodgingInvulnerable)`: true when Other is null, is the instigator, is a sword, or is dodging while invulnerable.

- [ ] **Step 1: Write the failing tests.** Test names and assertions:
  - `SoulsLike.Boss.FlyingSwords.ArcIsSymmetric`:
    - `ArcSlotOffset(2,5,60,120)` ≈ `(-30,0,180)`;
    - `ArcSlotOffset(0,5,60,120).Y` ≈ `-ArcSlotOffset(4,5,60,120).Y`, both non-zero;
    - `ArcSlotOffset(0,1,60,120)` ≈ `(-30,0,180)`.
  - `SoulsLike.Boss.FlyingSwords.LaunchesInSequence`:
    - `LaunchDelay(0,0.6,0.35)` == 0.6;
    - `LaunchDelay(4,0.6,0.35)` == 2.0.
  - `SoulsLike.Boss.FlyingSwords.BlockShatters`:
    - `ShouldShatter` is true for Blocked, GuardBroken and Parried;
    - false for Hit and Knockdown.
  - `SoulsLike.Boss.FlyingSwords.PassThroughRules`:
    - null → true;
    - instigator → true;
    - another sword → true;
    - dodging player → true;
    - plain player → false.
- [ ] **Step 2: Build, then run the suite.** Expected: compile error, because `SLFlyingSwordRules.h` doesn't exist yet.
- [ ] **Step 3: Implement the four functions** with the signatures above.
- [ ] **Step 4: Run the suite** (`bash .superpowers/sdd/2026-12-03-combat-sparks-sound/run-tests.sh`). Expected: all pass.
- [ ] **Step 5: Commit** (only after user approval; Source only).

### Task 2: `ASLFlyingSword` projectile

**Files:**
- Create: `Public/Combat/SLFlyingSword.h`, `Private/Combat/SLFlyingSword.cpp`
- Test: append to `SLFlyingSwordsTest.cpp`

**Interfaces:**
- Consumes:
  - `SLFlyingSwordRules::ShouldShatter` and `ShouldPassThrough`;
  - `USLBladeSocketComponent`;
  - `USLEffectTheme`;
  - `SLFeedbackFX::SpawnAt`.
- Produces:
  - `void Init(ASLCharacterBase* InInstigator, UStaticMesh* BladeMesh, const FVector& BladeStart, const FVector& BladeEnd, float InDamage, TSubclassOf<UGameplayEffect> InDamageEffect)`;
  - `void Launch(const FVector& TargetLocation)`: faces the target, sets velocity `Speed` along that line, enables overlap;
  - `bool IsLaunched() const`;
  - `UPROPERTY Speed = 2600`, `Lifetime = 4` (seconds after launch).
- Components:
  - `USphereComponent` root (radius 25, overlaps Pawn, collision off until `Launch`);
  - `UStaticMeshComponent` blade;
  - `UProjectileMovementComponent` (gravity 0, auto-activate false);
  - a `USLBladeSocketComponent` with the theme's Cascade trail started on `Launch`.
- On overlap with an `ASLCharacterBase` that is not passed through:
  1. Call `Other->ResolveHit(this, ESLAttackType::Light, false)`.
  2. If `ShouldShatter`:
     - Parried → execute `GameplayCue.Parry`, otherwise `GameplayCue.Block`;
     - spawn the theme impact;
     - destroy the sword.
  3. Otherwise, apply the damage spec from the instigator's ASC (`Data.Damage` = `InDamage`), execute `GameplayCue.Hit`, spawn the theme impact, and destroy the sword.
- On a world-static hit: spawn the impact and destroy the sword. A dodging-invulnerable target gets `OnAttackEvaded(Instigator)` and the sword keeps flying.

- [ ] **Step 1: Write the failing test** `SoulsLike.Boss.FlyingSwords.LaunchSetsVelocity`:
  - spawn the sword in a transient editor world (`FAutomationEditorCommonUtils::CreateNewMap` or `UWorld::CreateWorld`), and `Init` it with a null instigator and mesh;
  - before launch: `!IsLaunched()` and zero velocity;
  - after `Launch(Location + (1000,0,0))`: `IsLaunched()`, `Velocity.X ≈ Speed`, and actor forward ≈ +X.
- [ ] **Step 2: Build and run.** Expected: compile error.
- [ ] **Step 3: Implement `ASLFlyingSword`** as described.
- [ ] **Step 4: Run the suite.** Expected: all pass.
- [ ] **Step 5: Commit.**

### Task 3: `USLFlyingSwordsAbility` (summon and fire)

**Files:**
- Create: `Public/Abilities/SLFlyingSwordsAbility.h`, `Private/Abilities/SLFlyingSwordsAbility.cpp`
- Test: append to `SLFlyingSwordsTest.cpp`

**Interfaces:**
- Consumes:
  - Task 1 rules;
  - Task 2 `ASLFlyingSword::Init` and `Launch`;
  - `USLRetreatHopAbility` assets (`AM_Boss_RetreatHop`, `HopLift`).
- Produces:
  - `UCLASS USLFlyingSwordsAbility : public USLMeleeAttackAbility`;
  - `UPROPERTY`s: `SwordCount=5`, `LaunchInterval=0.35`, `SummonTime=0.6`, `ArcRadius=60`, `ArcHeight=120`, `RetreatBelowDistance=800`, `TObjectPtr<UAnimMontage> RetreatMontage`, `float RetreatLift=420`, `TSoftObjectPtr<UFXSystemAsset> SummonFlash` (= `p_Countess_BlinkStrikeFlash`), `TObjectPtr<USoundBase> LaunchSound`;
  - `int32 GetLiveSwordCount() const`.

**Behaviour:**
1. On activate, if the warp target is closer than `RetreatBelowDistance`:
   - play `RetreatMontage` plus a Z launch;
   - start summoning when that montage blends out.
2. Summon: spawn swords with `ArcSlotOffset` slots, attached to the avatar, each with a `SummonFlash`. Swords appear one by one, `SummonTime / SwordCount` apart.
3. Launch: on timers at `LaunchDelay(i,…)`, detach sword *i* and `Launch(TargetLocation + (0,0,40))`, using the target's location at that moment.
4. End the ability 0.3 s after the last launch.
5. `EndAbility` destroys every sword that has not been launched.

Damage per sword = 0.4 × `GetActiveSteps()[0].Damage` of `GA_Enemy_1H_Light`. Store this as the BP `SwordDamage` field, asserted by the content test in Task 6.

- [ ] **Step 1: Write the failing test** `SoulsLike.Boss.FlyingSwords.CancelledSummonLeavesNoSwords`. In the transient world:
  1. Spawn the boss BP.
  2. Grant and activate `GA_Boss_FlyingSwords`.
  3. Tick 0.3 s.
  4. Cancel the ability.
  5. Assert `GetLiveSwordCount() == 0`, and no `ASLFlyingSword` actors exist in the world that are not launched.
- [ ] **Step 2: Build and run.** Expected: compile error.
- [ ] **Step 3: Implement** as above.
- [ ] **Step 4: Run the suite.** Expected: Task 1–3 tests pass (the content tests fail until Task 6).
- [ ] **Step 5: Commit.**

### Task 4: `USLAirSlamAbility` (rise, hover, dive)

**Files:**
- Create: `Public/Abilities/SLAirSlamAbility.h`, `Private/Abilities/SLAirSlamAbility.cpp`
- Modify:
  - `Public/Abilities/SLMeleeAttackAbility.h` (add `UPROPERTY(EditDefaultsOnly) bool bGrantsParryCounter=false;`);
  - `Private/Abilities/SLMeleeAttackAbility.cpp`, in the `Parried` branch: if `bGrantsParryCounter`, call `SendGameplayEventToActor(TargetChar, SLGameplayTags::Event_ParryCounter, Payload{Instigator=Avatar, Target=Avatar})`;
  - `SLGameplayTags.h/.cpp`: add `Event_ParryCounter` ("Event.ParryCounter") and `Event_AirSlam_Land` ("Event.AirSlam.Land").
- Test: append to `SLFlyingSwordsTest.cpp`

**Interfaces — Produces:**
- `UCLASS USLAirSlamAbility : public USLMeleeAttackAbility`;
- `UPROPERTY TSoftObjectPtr<UFXSystemAsset> LandingEffect`, `TObjectPtr<USoundBase> LandingSound`, `TSubclassOf<UCameraShakeBase> LandingShake`, `float LandingShakeScale=0.6`.

**Behaviour:**
- Activate sets `MOVE_Flying`, so montage root motion lifts the boss about 1 m and then dives.
- Sword glow (spec 3_1): on activate, start the owner's combat-component trail and keep it running until the end of the ability. This needs a public `USLCombatComponent::SetSustainedTrail(bool)`, so the red Countess trail stays lit through the rise, hover and dive.
- `EndAbility` always sets `MOVE_Walking`. This covers cancel, stagger, parry and death.
- On `Event.AirSlam.Land` (an anim notify in the montage), spawn the landing effect, sound and shake at the capsule bottom.

- [ ] **Step 1: Write the failing tests:**
  - `SoulsLike.Boss.AirSlam.AirSlamRestoresWalking`: in the transient world, spawn the boss, activate `GA_Boss_AirSlam`, and assert the movement mode is Flying. Cancel the ability and assert it is Walking.
  - `SoulsLike.Boss.AirSlam.ParryCounterOffByDefault`: `GetDefault<USLMeleeAttackAbility>()->GrantsParryCounter()` is false.
- [ ] **Step 2: Build and run.** Expected: compile error.
- [ ] **Step 3: Implement** the tags, the flag with its getter `GrantsParryCounter()`, the event send, and the ability.
- [ ] **Step 4: Run the suite.** Expected: these tests pass.
- [ ] **Step 5: Commit.**

### Task 5: Player counter: `USLParryCounterAbility` and `ASLSlashProjectile`

**Files:**
- Create:
  - `Public/Abilities/SLParryCounterAbility.h`, `Private/Abilities/SLParryCounterAbility.cpp`;
  - `Public/Combat/SLSlashProjectile.h`, `Private/Combat/SLSlashProjectile.cpp`.
- Test: append to `SLFlyingSwordsTest.cpp`

**Interfaces — Produces:**
- `USLParryCounterAbility : USLGameplayAbility`:
  - triggered by the gameplay event `Event.ParryCounter`;
  - `UPROPERTY`s: `TObjectPtr<UAnimMontage> CounterMontage` (from `AS_1Hand_Base_Jump_Attack_1`), `TSubclassOf<ASLSlashProjectile> SlashClass`, `float SlashDamage`, `TSubclassOf<UGameplayEffect> DamageEffect`, `float FireDelay=0.25`.
  - On activate: face the payload instigator, play the montage, and after `FireDelay` spawn the slash at blade-mid and fire it at the instigator.
- `ASLSlashProjectile : AActor`:
  - `void Fire(ASLCharacterBase* InInstigator, AActor* InTarget, float InDamage, TSubclassOf<UGameplayEffect> InEffect)`;
  - `Speed=2500`, `Lifetime=1.5`;
  - a Niagara visual (`NS_Lightning_Slash`) and an impact (`NS_Lightning_Slash_Impact`);
  - it damages only `InTarget` (unblockable: it applies the damage spec directly with `GameplayCue.Hit`), ignores everything else, and is destroyed on impact or when its lifetime ends.

- [ ] **Step 1: Write the failing test** `SoulsLike.Player.ParryCounter.SlashIgnoresInstigatorAndExpires`. In the transient world:
  - fire a slash from A at B;
  - overlap with A → still alive, no damage;
  - after ticking beyond `Lifetime` with no hit → destroyed.
- [ ] **Step 2: Build and run.** Expected: compile error.
- [ ] **Step 3: Implement** both classes.
- [ ] **Step 4: Run the suite.** Expected: these tests pass.
- [ ] **Step 5: Commit.**

### Task 6: Content and wiring (headless, editor closed)

**Files:**
- Test: append `SoulsLike.Boss.Content.FlyingSwordsStringReady` and `SoulsLike.Player.Content.ParryCounterReady` to `SLFlyingSwordsTest.cpp`.

**Content to create:**
1. **`AM_Boss_AirSlam`**, in `/Game/SoulsLike/Enemies/Boss`:
   - enable root motion on `AS_1Hand_Base_Skill_3_1/_2/_3`;
   - three segments in `DefaultSlot`; segment 2 has play rate = 1.67 / 0.25 (hover ≈ 0.25 s);
   - an `SLAnimNotifyState_WeaponTrace` on the dive part of segment 3;
   - the existing windup notify state on segment 2 (blue telegraph);
   - an `SLAnimNotify_GameplayEvent` with `Event.AirSlam.Land` at the landing frame (root Z reaches 0, about 0.5 s into `_3`).
2. **`GA_Boss_AirSlam`** (parent `USLAirSlamAbility`), configured like the boss light abilities:
   - one step with this montage, damage = the boss heavy step damage;
   - `AttackType` Light;
   - `bGrantsParryCounter` true;
   - `LandingEffect` = `p_CountessUlt_GroundImpactFX`;
   - landing sound from `RealisticSwordSoundEffects` or the Greystone impact (pick by ear with the user).
3. **`GA_Boss_FlyingSwords`** (parent `USLFlyingSwordsAbility`):
   - one step with a cast montage from `OneHand_Base/Buff_Weapon`;
   - `SwordDamage` = 0.4 × the boss light step damage;
   - `RetreatMontage` = `AM_Boss_RetreatHop`;
   - `SummonFlash` = `p_Countess_BlinkStrikeFlash`;
   - `LaunchSound` = a whoosh from `WhooshSFXPackLite`.
4. **Boss `StartupAbilities`** += both abilities.
5. **`DA_MoveSet_Swordsman`** new string "Ucan kiliclar":
   - Links: [FlyingSwords ×1, Gap 0], [AirSlam ×1, Gap 0];
   - MinRange 0, MaxRange 1500;
   - Weight 1.2, Cooldown 20, PhaseMask 0b11, OpeningTime 1.0, RetreatChance 0.
6. **Player**: `GA_Player_ParryCounter` (parent `USLParryCounterAbility`):
   - `CounterMontage` from `AS_1Hand_Base_Jump_Attack_1`;
   - `SlashDamage` = 1.5 × `GA_1H_HeavyAttack` step 0 damage;
   - added to `BP_SLPlayer` `StartupAbilities`.

- [ ] **Step 1: Write the failing content tests.** They assert all of the following:
  - the string exists with the links in this order, cooldown 20, mask 0b11;
  - both abilities are in the boss `StartupAbilities`;
  - `GA_Boss_AirSlam` has `GrantsParryCounter()`, a root-motion montage, and `AttackType` Light;
  - `SwordDamage` ≈ 0.4 × the boss light damage;
  - the player has a `USLParryCounterAbility` subclass, triggered by `Event.ParryCounter`, with `SlashDamage` ≈ 1.5 × the player heavy damage.
- [ ] **Step 2: Run the suite.** Expected: only these two fail.
- [ ] **Step 3: Run the headless content script** (scratchpad `content_flying_swords.py`) with the editor closed.
- [ ] **Step 4: Run the suite in a fresh process.** Expected: all pass.
- [ ] **Step 5: Hand over to the user for playtest.** Checklist:
  - swords appear and fire one by one;
  - dodge passes through;
  - block makes a "ting" and the sword shatters;
  - the hover glint is blue;
  - the dive lands with an impact;
  - a parry makes the boss stagger and the player counter fires automatically.

## Execution notes
- The executor is Native (this session), as for the previous plan.
- Ledger: `.superpowers/sdd/2026-12-03-flying-swords/progress.md`.
