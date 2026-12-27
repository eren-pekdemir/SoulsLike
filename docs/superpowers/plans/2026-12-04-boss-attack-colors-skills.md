# Boss Attack Colors & Skills Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fixed blue/red colors on chosen boss attacks (last hit only), blue parry → stagger, red dodge → slash wave, block never breaks except on red, a boss that never idles, three new skills, and a weapon-trace debug mode to find missing hits.

**Architecture:** A new `ESLAttackColor` set on `USLMeleeAttackAbility` (overridable per move-set link) decides the color of the ability's last weapon-trace window only. `ResolveHit` takes that color and applies the color rules. Telegraph glint moves from step start to a montage event (`Event.Attack.Flash`). Content (montages, abilities, move set, personality) is built headless with the editor closed.

**Tech Stack:** UE 5.8 C++, GAS, StateTree, UE automation tests, headless Python (`UnrealEditor-Cmd -run=pythonscript`).

**Spec:** `docs/superpowers/specs/2026-12-04-boss-attack-colors-skills-design.md`

## Global Constraints

- Never commit `Content/`, `Config/DefaultEditor.ini`, `Config/DefaultInput.ini`. Commit only on the user's approval (noreply email, no Co-Authored-By).
- C++ builds and content scripts need the editor closed (ask the user; Live Coding blocks Build.bat).
- Build: `powershell Build.bat SoulsLikeEditor Win64 Development -Project=<uproject> -WaitMutex`.
- Tests: `bash .superpowers/sdd/2026-12-03-combat-sparks-sound/run-tests.sh` (all `SoulsLike.*`; currently 82/82).
- Unity build: anon-namespace helpers need unique per-file names.
- Code comments in Turkish, matching the codebase.
- Color only on the **last hit** of a colored ability; everything else `None`.
- `None` attacks keep today's rules for everyone (heavy = not parryable, blockable). Player block against `None`/`Blue` never breaks, even at zero resource.

## Review Focus

1. Ability ended/cancelled mid-string: the link color override must not leak into the next activation of the same ability (e.g. AirSlam solo after AirSlam-with-swords). → test `ColorOverrideClearedOnEnd` in Task 1.
2. Single-trace montages (AirSlam, Iai): the only window is the last one and must carry the color. → `HitColorSingleWindow` in Task 1.
3. Enemy parrying the player's heavy attack via `ParryChance`: must stay impossible (player attacks are `None`). → `PlainHeavyStillNotParryable` in Task 2.
4. Red dodge while the slash wave's target dies or is destroyed mid-flight: no crash, wave just expires. → `SlashWaveSurvivesDeadTarget` in Task 5.
5. Two flash moments overlapping (Skill 6 flash during a perfect-dodge slow-mo): the existing moment ownership must not leave global dilation stuck below 1. → `FlashMomentRestoresTime` in Task 3.

---

### Task 1: Attack color type and the last-hit rule

**Files:**
- Create: `Public/Combat/SLAttackColor.h`
- Modify: `Public/Abilities/SLMeleeAttackAbility.h`, `Private/Abilities/SLMeleeAttackAbility.cpp`
- Test: `Private/Tests/SLAttackColorTest.cpp`

**Interfaces:**
- Produces:
  - `UENUM(BlueprintType) enum class ESLAttackColor : uint8 { None, Blue, Red };`
  - On `USLMeleeAttackAbility`: `UPROPERTY(EditDefaultsOnly, Category="Attack") ESLAttackColor AttackColor = ESLAttackColor::None;` and `UPROPERTY(EditDefaultsOnly, Category="Attack") bool bFlashSlowMo = false;`
  - `void SetColorOverride(ESLAttackColor Color);` `void ClearColorOverride();` `ESLAttackColor GetEffectiveColor() const;`
  - `static ESLAttackColor HitColor(ESLAttackColor Effective, bool bLastStep, int32 TraceIndex, int32 TracesInStep);` returns `Effective` only when `bLastStep && TraceIndex == FMath::Max(TracesInStep,1) - 1`, else `None`.
  - `ESLAttackColor GetCurrentHitColor() const;` the color of the trace window currently open (uses `ComboIndex == GetActiveSteps().Num()-1` and `TracesEnded` as the window index).

- [ ] **Step 1: Write the failing tests** in `SLAttackColorTest.cpp`
  - `SoulsLike.Combat.Color.HitColorOnlyLastHit`: `HitColor(Blue, true, 2, 3) == Blue`; `HitColor(Blue, true, 0, 3) == None`; `HitColor(Blue, false, 2, 3) == None`; `HitColor(Red, true, 1, 2) == Red`.
  - `SoulsLike.Combat.Color.HitColorSingleWindow`: `HitColor(Red, true, 0, 1) == Red`; `HitColor(Red, true, 0, 0) == Red`.
  - `SoulsLike.Combat.Color.EffectiveUsesOverride`: on `NewObject<USLMeleeAttackAbility>()`, default `GetEffectiveColor() == None`; after `SetColorOverride(Red)` → `Red`; after `ClearColorOverride()` → back to `AttackColor`.
  - `SoulsLike.Combat.Color.ColorOverrideClearedOnEnd`: spawn the polish boss (pattern from `SLSwordSkillPolishTest.cpp`), get the `GA_Boss_AirSlam` instance, `SetColorOverride(Blue)`, activate, cancel it, then `GetEffectiveColor() == AttackColor`.
- [ ] **Step 2: Build and run.** Expected: build fails (`ESLAttackColor` undefined).
- [ ] **Step 3: Implement** the header and members above. `EndAbility` calls `ClearColorOverride()`.
- [ ] **Step 4: Build and run the suite.** Expected: new tests pass, 82 old pass.
- [ ] **Step 5: Commit** (after user approval) `feat: attack color type with last-hit rule`.

### Task 2: Color rules in ResolveHit

**Files:**
- Modify: `Public/Characters/SLCharacterBase.h`, `Private/Characters/SLCharacterBase.cpp`, `Private/Abilities/SLMeleeAttackAbility.cpp` (hit path ~line 250–260), `Private/Combat/SLFlyingSword.cpp:232`
- Test: `Private/Tests/SLAttackColorTest.cpp`

**Interfaces:**
- Consumes: `ESLAttackColor`, `USLMeleeAttackAbility::GetCurrentHitColor()`.
- Produces:
  - `ESLHitResult ResolveHit(AActor* Attacker, ESLAttackType Type, bool bUnblockable = false, ESLAttackColor Color = ESLAttackColor::None);` (color appended so existing calls compile).
  - `bool ReceiveParried(AActor* Parrier, ESLAttackColor Color = ESLAttackColor::None);`

Rules (in order, after the existing staggered+heavy knockdown and `bUnblockable` checks):
1. `Red`: not parryable. Blocking → `BreakGuard(Attacker)`, return `GuardBroken`. Else `Hit`.
2. Parry check: `Blue` is parryable regardless of `AttackType`; `None` keeps `Type != Heavy`. Front-hit + timed/chance parry as today; calls `ReceiveParried(this, Color)`.
3. `ReceiveParried` with `Blue` on a guard-bar character: cancel attack abilities, `BreakGuard(Parrier)`, return true. `None`: today's guard drain.
4. Block: `SpendBlockResource` as today; if `!bUseGuardBar` (player) never break: return `Blocked` even at 0.
- Melee hit passes `GetCurrentHitColor()`; also replace `bBlockedByTarget`'s `!bUnblockable` so a `Red` hit isn't counted as blocked for the lethal-finisher check. Flying sword passes `None`.

- [ ] **Step 1: Write the failing tests** (spawn `BP_SLPlayer` as defender and the polish boss as attacker, facing each other; block via the player's block ability as in `BlockedSwordPushesBack`; parry via loose tag `State_Parrying`):
  - `SoulsLike.Combat.Color.RedBreaksPlayerBlock`: blocking, `ResolveHit(Boss, Light, false, Red) == GuardBroken`, player has `State_Staggered`.
  - `SoulsLike.Combat.Color.RedNotParryable`: `State_Parrying`, `ResolveHit(Boss, Light, false, Red) == Hit`.
  - `SoulsLike.Combat.Color.BlueParryStaggersBoss`: `State_Parrying`, `ResolveHit(Boss, Heavy, false, Blue) == Parried`; boss has `State_Staggered`; boss guard == max guard.
  - `SoulsLike.Combat.Color.PlainParryDrainsGuard`: `ResolveHit(Boss, Light, false, None) == Parried`; boss not staggered; guard == max − `ParryGuardDamage`.
  - `SoulsLike.Combat.Color.PlainHeavyStillNotParryable`: `State_Parrying` + blocking, `ResolveHit(Boss, Heavy, false, None) == Blocked`.
  - `SoulsLike.Combat.Color.PlayerBlockNeverBreaks`: set the player's block resource (stamina/focus, whichever `SpendBlockResource` uses for the player) to 0; blocking; `ResolveHit(Boss, Heavy, false, None) == Blocked` three times in a row.
- [ ] **Step 2: Build and run.** Expected: the four color tests fail (extra arg ignored / wrong results), `PlainHeavyStillNotParryable` passes.
- [ ] **Step 3: Implement** the rules above.
- [ ] **Step 4: Build and run the suite.** Expected: all green, including old block/parry tests.
- [ ] **Step 5: Commit** `feat: color decides parry and guard break`.

### Task 3: Telegraph by color, flash event, Skill 6 slow-mo

**Files:**
- Modify: `Public/Combat/SLCombatComponent.h`, `Private/Combat/SLCombatComponent.cpp:166`, `Private/Abilities/SLMeleeAttackAbility.cpp:160-166`, `Private/Abilities/SLAirSlamAbility.cpp:121`, `Public/SLGameplayTags.h`, `Private/SLGameplayTags.cpp`, `Public/Combat/SLCombatMomentSubsystem.h`, `Private/Combat/SLCombatMomentSubsystem.cpp`, `Public/Combat/SLCombatFeelSettings.h`
- Test: `Private/Tests/SLAttackColorTest.cpp`

**Interfaces:**
- Produces:
  - `void PlayTelegraph(ESLAttackColor Color, bool bFirstStep);` (replaces the bool overload). `None` → no glint, no `StartTelegraphFlash`; voice rule unchanged (heavy-or-chance needs the type: add `bool bHeavyVoice` param → final signature `PlayTelegraph(ESLAttackColor Color, bool bFirstStep, bool bHeavyVoice)`).
  - `static bool ShowsGlint(ESLAttackColor Color);` `static FLinearColor GlintColorFor(ESLAttackColor Color);` (Blue → `GlintParryableColor`, Red → `GlintUnparryableColor`, scale `GlintHeavyScale` for Red).
  - Tag `Event_Attack_Flash` = `"Event.Attack.Flash"`.
  - `void USLCombatMomentSubsystem::PlayAttackFlashMoment(const AActor* Source);` using new settings `AttackFlashSlowMoDilation = 0.4f`, `AttackFlashSlowMoTime = 0.25f`.
- Behavior: `PlayStep` calls `PlayTelegraph(None, Index==0, AttackType==Heavy)` (voice only). The melee ability waits for `Event_Attack_Flash` (`UAbilityTask_WaitGameplayEvent`, not only-once) and calls `PlayTelegraph(GetEffectiveColor(), true, false)` and, if `bFlashSlowMo`, `PlayAttackFlashMoment`. AirSlam's apex call uses `GetEffectiveColor()`.

- [ ] **Step 1: Write the failing tests**
  - `SoulsLike.Combat.Color.PlainHasNoGlint`: `!ShowsGlint(None)`, `ShowsGlint(Blue)`, `ShowsGlint(Red)`; `GlintColorFor(Blue) == Settings->GlintParryableColor`; `GlintColorFor(Red) == Settings->GlintUnparryableColor`.
  - `SoulsLike.Combat.Color.FlashMomentSlowsTime`: in a test world, `PlayAttackFlashMoment(nullptr)` → global dilation ≈ 0.4; after `Advance(0.5)` → 1.
  - `SoulsLike.Combat.Color.FlashMomentRestoresTime`: `PlayPerfectDodgeMoment` then `PlayAttackFlashMoment`, `Advance(1.0)` → global dilation == 1.
- [ ] **Step 2: Build and run.** Expected: compile fail on `ShowsGlint`/`PlayAttackFlashMoment`.
- [ ] **Step 3: Implement**; update every `PlayTelegraph` caller (grep).
- [ ] **Step 4: Build and run the suite.** Expected: all green (the `FlashAtApex` test may need its expectation moved to the color path; that's a ruling, not a skip).
- [ ] **Step 5: Commit** `feat: glint only on colored hits, flash event and slow-mo`.

### Task 4: Move-set link color override

**Files:**
- Modify: `Public/AI/SLMoveSet.h` (`FSLStringLink`), `Private/AI/SLMeleeAttackTask.cpp` (the two `TryActivateAbilityByClass` sites, ~186 and ~291), `Public/AI/SLBossRules.h`, `Private/AI/SLBossRules.cpp`
- Test: `Private/Tests/SLBossRulesTest.cpp`

**Interfaces:**
- Consumes: `SetColorOverride`, `ClearColorOverride`.
- Produces:
  - On `FSLStringLink`: `UPROPERTY(EditAnywhere) bool bOverrideColor = false;` `UPROPERTY(EditAnywhere, meta=(EditCondition="bOverrideColor")) ESLAttackColor Color = ESLAttackColor::None;`
  - `static void SLBossRules::ApplyLinkColor(USLMeleeAttackAbility* Instance, const FSLStringLink& Link);` (override if `bOverrideColor`, else clear). Called on the spec's primary instance right before each `TryActivateAbilityByClass`.

- [ ] **Step 1: Write the failing test** `SoulsLike.Boss.Rules.LinkColorOverride`: instance with `AttackColor = None`; link with `bOverrideColor=true, Color=Red` → effective `Red`; link with `bOverrideColor=false` → effective `None` (clears a stale override).
- [ ] **Step 2: Build and run.** Expected: compile fail.
- [ ] **Step 3: Implement** and wire into both activation sites.
- [ ] **Step 4: Build and run the suite.** Expected: green.
- [ ] **Step 5: Commit** `feat: move-set links can recolor an ability`.

### Task 5: Red dodge slash wave

**Files:**
- Create: `Public/Combat/SLSlashWave.h`, `Private/Combat/SLSlashWave.cpp`
- Modify: `Private/Characters/SLPlayerCharacter.cpp` (`OnAttackEvaded`, after the teleport), `Public/Combat/SLCombatFeelSettings.h`, `Config/DefaultGame.ini` (wave FX)
- Test: `Private/Tests/SLSlashWaveTest.cpp`

**Interfaces:**
- Consumes: `GetCurrentHitColor()` on the attacker's active `USLMeleeAttackAbility` (find via its ASC's activatable specs, `IsActive()`).
- Produces:
  - `ASLSlashWave` (AActor): `static ASLSlashWave* Launch(UWorld* World, AActor* Instigator, AActor* Target, const FVector& From);` Moves by a looping world timer (actor Tick doesn't run in tests) at `SlashWaveSpeed`; on reaching within 80 cm of the target: `ApplyDirectDamage(SlashWaveDamage, Instigator)`, sends `Event_HitReact` to the target, cancels the target's `Ability_Attack` abilities, spawns the impact FX, destroys itself. Lifetime cap `SlashWaveMaxTime`.
  - Settings: `SlashWaveDamage = 60.f`, `SlashWaveSpeed = 2500.f`, `SlashWaveHeight = 150.f`, `SlashWaveMaxTime = 1.f`, `TSoftObjectPtr<UNiagaraSystem> SlashWaveEffect`, `SlashWaveImpact`. Ini: `NS_Holy_Slash` / `NS_Holy_Slash_Impact` from `/Game/Hack_And_Slash_FX/VFX_Niagara/`.
  - `OnAttackEvaded`: if that color is `Red`, `ASLSlashWave::Launch(World, this, Attacker, GetActorLocation() + Up * SlashWaveHeight)`.

- [ ] **Step 1: Write the failing tests**
  - `SoulsLike.Combat.SlashWave.HitsTargetOnce`: boss at 600 cm, launch, `Advance(1.0)` → boss health == start − 60; wave destroyed.
  - `SoulsLike.Combat.SlashWave.ExpiresWithoutTarget`: target 5000 cm away, `Advance(1.5)` → wave destroyed, no damage.
  - `SoulsLike.Combat.SlashWave.SurvivesDeadTarget`: launch, destroy the boss after `Advance(0.1)`, `Advance(1.2)` → no crash, wave destroyed.
- [ ] **Step 2: Build and run.** Expected: compile fail.
- [ ] **Step 3: Implement** the actor, settings and the `OnAttackEvaded` hook.
- [ ] **Step 4: Build and run the suite.** Expected: green.
- [ ] **Step 5: Commit** `feat: perfect dodge on red sends a slash wave`.

### Task 6: Weapon-trace debug mode

**Files:**
- Modify: `Private/Combat/SLCombatComponent.cpp` (draw at ~473), `Private/Animation/SLAnimNotifyState_WeaponTrace.cpp`
- Test: `Private/Tests/SLAttackColorTest.cpp`

**Interfaces:**
- Produces: console variable `sl.DebugWeaponTrace` (int, default 0), read via `static bool USLCombatComponent::IsTraceDebugOn()`; drawing runs when `bDrawDebug || IsTraceDebugOn()`. With it on, `UE_LOG(LogTemp, Display, ...)` lines: `"[Trace] %s %s window open"`, `"... window closed, hits=%d"` (owner, montage name) and `"... hit %s"`.

- [ ] **Step 1: Write the failing test** `SoulsLike.Combat.Trace.DebugCVarToggles`: `IsTraceDebugOn()` false; set CVar to 1 via `IConsoleManager`; true; reset to 0.
- [ ] **Step 2–4:** build, implement, run suite green.
- [ ] **Step 5: Commit** `feat: weapon trace debug console variable`.

### Task 7: Content — new skills, colors, move set, never idle

**Files:**
- Create: scratchpad script `content_boss_colors.py` (not committed), uses `USLMontageTools` and new editor helper `USLMontageTools::AddNotifyState(UAnimMontage*, TSubclassOf<UAnimNotifyState>, float Start, float Duration)` + `AddGameplayEventNotify(UAnimMontage*, FGameplayTag, float Time)` in `Editor/SLMontageTools` (C++, built first).
- Test: `Private/Tests/SLBossAbilityTest.cpp`

Content to produce (editor closed):
- Montages `/Game/SoulsLike/Enemies/Boss/AM_Boss_Skill6`, `AM_Boss_Skill9`, `AM_Boss_Skill11` (DefaultSlot) from `AS_1Hand_Base_Skill_6/9/11`. Hit windows: sample `hand_r` world speed with `AnimationLibrary.get_bone_pose_for_time` at 60 Hz; each speed peak above 60% of max = one swing; `WeaponTrace` window = peak ± 0.08 s; `MotionWarping` window from 0 to first window start (same warp target name as `AM_1H_Skill_Flurry`). `Event.Attack.Flash` at last window start − 0.35 s.
- `AM_Boss_AirSlam`: add `Event.Attack.Flash` at its trace window start − 0.35 s (the apex flash stays).
- Ability BPs (duplicate `GA_Boss_Flurry`): `GA_Boss_Skill6` (AttackColor Blue, bFlashSlowMo true), `GA_Boss_Skill9` (Blue), `GA_Boss_Skill11` (Red); each one step with its montage. All other boss/enemy abilities `None`.
- Swordsman `StartupAbilities` += the three.
- `DA_MoveSet_Swordsman`: "Ucan kiliclar" AirSlam link `bOverrideColor=true, Blue`; new strings "Tek AirSlam" (AirSlam, override Red, range 300–900), "Hafif + Skill6" (Light x3 → Skill6), "Skill9 + Hafif" (Skill9 → Light x2), "Skill11" (range 0–260), weights ~0.8. Every string `OpeningTime = 0.3`; plain strings `RetreatChance = 0.4`.
- Swordsman personality: `AttackInterval = (0.2, 0.6)`, `ChainAttackChance = 1`.

- [ ] **Step 1: Write the failing test** `SoulsLike.Boss.Abilities.ColorsMatchDesign`: load the three new GA CDOs → colors Blue/Blue/Red, Skill6 `bFlashSlowMo`; each montage `CountWeaponTraces >= 1`; `GA_Enemy_1H_Light/Heavy`, Flurry, Iai, AirSlam CDO color `None`; move set: link AirSlam after FlyingSwords overrides Blue, a string whose first link is AirSlam overrides Red; every string `OpeningTime <= 0.3`; Swordsman personality `AttackInterval.Y <= 0.6`.
- [ ] **Step 2: Run.** Expected: FAIL (assets missing).
- [ ] **Step 3: Build the editor helpers, run the content script, verify in a fresh run** (per the headless-save memory: re-load and print in a second commandlet run).
- [ ] **Step 4: Run the suite.** Expected: green.
- [ ] **Step 5:** No commit of `Content/`; commit only the editor helper C++ and the test.

### Task 8: Playtest round with the user

- [ ] Ask the user to play with `sl.DebugWeaponTrace 1` and report (a) which swings miss, (b) feel of colors, Skill 6 slow-mo, stagger length, slash wave, idle time.
- [ ] Fix missed swings by moving trace windows (headless) or blade reach; re-run suite.
