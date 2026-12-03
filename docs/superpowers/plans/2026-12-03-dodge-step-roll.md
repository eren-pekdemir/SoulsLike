# Dodge Step → Roll Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Space becomes a short quick step; a second press right after a step becomes a roll; ghosts are replaced by a dust puff.

**Architecture:** The step-or-roll decision is a pure function in a new `SLDodgeRules` namespace (testable). `USLDashAbility` (per-actor instance, already retriggerable) keeps moving the character with a root-motion constant force; it remembers its last move and end time, asks the rule which move to do, and picks distance/duration/i-frames/montages for that move. Presses during a step are already held by the player's input buffer (State.Dodging blocks activation) and fire when the step ends, which lands inside the chain window.

**Tech Stack:** UE 5.8 C++, GAS, UE Automation tests, headless editor Python for the Blueprint.

**Spec:** `docs/superpowers/specs/2026-12-03-dodge-step-roll-design.md`

## Global Constraints

- Step ≈ 180 cm over 0.15 s; roll ≈ 300 cm over 0.40 s; roll invulnerable 0.30 s; roll chain window 0.25 s. All config (Project Settings → SoulsLike Combat Feel → Dash).
- Chain is step → roll only; after a roll the next press is a step.
- No ghosts on step or roll (GhostCount default 0). Perfect-dodge ghost stays.
- Invulnerability, perfect dodge and the dash attack keep working.
- No new animations; roll montages `AM_1H_Roll_*`, step montages `AM_1H_Dash_*` (index order: 0 F, 1 F_R45, 2 F_R90, 3 B_R45, 4 B, 5 B_L45, 6 F_L90, 7 F_L45 — match the existing `DirectionalMontages` order on GA_1H_Dash; read it before assigning).
- Header changes need a full build with the SoulsLike editor closed. Never commit Content/, DefaultEditor.ini, DefaultInput.ini.
- Tests: `UnrealEditor-Cmd SoulsLike.uproject -ExecCmds="Automation RunTests SoulsLike;Quit" -unattended -nullrhi -nop4 -nosplash`; results in `Saved/Logs/SoulsLike.log` (`Result={Success}`).

## Review Focus

1. No direction input on the second press → back step then back roll (roll uses the back montage, index 4).
2. Press during a roll → buffered, fires as a step after the roll (never roll → roll).
3. Perfect dodge during a roll cancels the roll cleanly (root motion removed, i-frames tag removed, timers cleared).
4. GA_1H_Dash with fewer than 8 roll montages → roll still moves, just no animation (no crash, no index out of range).
5. A step that ended long ago (> window) → the next press is a step, also after the player is hit mid-step (ability cancelled: its end time must still be recorded).

---

### Task 1: Step-or-roll rule

**Files:**
- Create: `Source/SoulsLike/Public/Abilities/SLDodgeRules.h`, `Source/SoulsLike/Private/Abilities/SLDodgeRules.cpp`
- Test: `Source/SoulsLike/Private/Tests/SLDodgeRulesTest.cpp`

**Interfaces:**
- Produces: `enum class ESLDodgeMove : uint8 { Step, Roll };` and `namespace SLDodgeRules { SOULSLIKE_API ESLDodgeMove ChooseMove(ESLDodgeMove LastMove, float LastEndTime, float Now, float ChainWindow); }`

- [ ] **Step 1: Write the failing tests** (`IMPLEMENT_SIMPLE_AUTOMATION_TEST`, `EditorContext|EngineFilter`)
  - `SoulsLike.Dodge.Rules.FirstPressIsStep`: `ChooseMove(Step, -100.f, 5.f, 0.25f) == Step`
  - `SoulsLike.Dodge.Rules.PressInsideWindowAfterStepIsRoll`: `ChooseMove(Step, 5.f, 5.2f, 0.25f) == Roll`; boundary `ChooseMove(Step, 5.f, 5.25f, 0.25f) == Roll`
  - `SoulsLike.Dodge.Rules.PressAfterWindowIsStep`: `ChooseMove(Step, 5.f, 5.3f, 0.25f) == Step`
  - `SoulsLike.Dodge.Rules.RollNeverChainsToRoll`: `ChooseMove(Roll, 5.f, 5.1f, 0.25f) == Step`
- [ ] **Step 2: Build, expect compile failure** (`SLDodgeRules.h` not found).
- [ ] **Step 3: Implement `ChooseMove`** — Roll iff `LastMove == Step && Now - LastEndTime <= ChainWindow`.
- [ ] **Step 4: Build and run tests** — Expected: the 4 new tests pass, existing 12 boss tests still pass.
- [ ] **Step 5: Commit** `feat: step-or-roll dodge rule`

### Task 2: Dash ability does step and roll, dust instead of ghosts

**Files:**
- Modify: `Source/SoulsLike/Public/Combat/SLCombatFeelSettings.h` (Dash section)
- Modify: `Source/SoulsLike/Public/Abilities/SLDashAbility.h`, `Source/SoulsLike/Private/Abilities/SLDashAbility.cpp`
- Test: `Source/SoulsLike/Private/Tests/SLDodgeRulesTest.cpp` (add)

**Interfaces:**
- Consumes: `SLDodgeRules::ChooseMove`, `ESLDodgeMove`.
- Produces: settings `DashDistance=180`, `DashDuration=0.15`, `RollDistance=300`, `RollDuration=0.40`, `RollInvulnerableTime=0.30`, `RollChainWindow=0.25`, `RollMontageRate=1.4`, `GhostCount=0`, `TSoftObjectPtr<UFXSystemAsset> DashDustEffect` (default `/Game/TrailPack/Particles/Cascade/Speed/Trail_Sparks/P_SpeedDust.P_SpeedDust`); on `USLDashAbility`: `UPROPERTY(EditDefaultsOnly, Category="Dash") TArray<TObjectPtr<UAnimMontage>> RollMontages;` (same 8-way order as `DirectionalMontages`).

- [ ] **Step 1: Write the failing test** `SoulsLike.Dodge.Settings.StepIsShortRollIsLonger`: on `GetDefault<USLCombatFeelSettings>()`, `DashDistance <= 200`, `RollDistance > DashDistance`, `RollDuration > DashDuration`, `RollChainWindow > 0`, `GhostCount == 0`, `!DashDustEffect.IsNull()`.
- [ ] **Step 2: Build, expect compile failure** (`RollDistance` not a member).
- [ ] **Step 3: Implement.**
  - Settings fields above (Config, EditAnywhere, Dash category, ClampMin like neighbours).
  - `USLDashAbility` members `ESLDodgeMove LastMove = ESLDodgeMove::Step; float LastMoveEndTime = -100.f; ESLDodgeMove CurrentMove = ESLDodgeMove::Step;`.
  - `ActivateAbility`: `CurrentMove = ChooseMove(LastMove, LastMoveEndTime, Now, Feel->RollChainWindow)`; distance/duration/i-frame time/montage list/rate from the move (back-step distance still used for a step without input; a roll without input goes back with `RollDistance`). Montage index guard: play only when the chosen array has 8 entries and the entry is non-null.
  - Spawn `DashDustEffect` at the feet (capsule bottom) on activation: `UNiagaraSystem` via `UNiagaraFunctionLibrary::SpawnSystemAtLocation`, `UParticleSystem` via `UGameplayStatics::SpawnEmitterAtLocation`.
  - `EndAbility` (both normal and cancelled): `LastMove = CurrentMove; LastMoveEndTime = Now;` before the existing cleanup.
- [ ] **Step 4: Build and run all tests** — Expected: 17/17 pass.
- [ ] **Step 5: Commit** `feat: short dodge step that chains into a roll`

### Task 3: Roll montages on GA_1H_Dash (content, not committed)

**Files:**
- Create: scratchpad `set_dash_roll_montages.py`, `verify_dash_roll_montages.py`

- [ ] **Step 1: Run the verify script first** — Expected: `roll_montages=0` (RED).
- [ ] **Step 2: Assign** `RollMontages` on the GA_1H_Dash CDO from `/Game/SoulsLike/Animations/OneHand/AM_1H_Roll_*` in the same direction order as its `DirectionalMontages` (map by name suffix), compile, save with `only_if_is_dirty=False`. Editor for SoulsLike must be closed.
- [ ] **Step 3: Verify in a fresh run** — Expected: 8 roll montages, each suffix matches the step montage at the same index; `DirectionalMontages` unchanged.
- [ ] **Step 4: Hand off to play-test** (spec values are starting points): step distance, roll distance, chain window, dust asset.
