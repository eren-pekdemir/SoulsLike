# Combat Sparks and Sound (pass 1) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Parry, block, hit and boss heavy contact look and sound distinct and weighty; enemies (and the boss, with its own voice) grunt; the boss's Iai slash is red.

**Architecture:** New layers come from `USLCombatFeelSettings` (Project Settings → SoulsLike Combat Feel) and code; existing GameplayCue Blueprints stay untouched. A small `SLFeedbackFX` helper (one file pair) holds the pure rules (no-repeat pick, boss-heavy ground rule, voice fallback) and one spawn function that takes Niagara or Cascade. Boss voice comes from a `USLVoiceSet` data asset on `ASLEnemyCharacter`.

**Tech Stack:** UE 5.8 C++, GAS, Niagara + Cascade, UE Automation tests, headless editor Python for Content.

**Spec:** `docs/superpowers/specs/2026-12-03-combat-sparks-sound-design.md`

## Global Constraints

- Every new pick is a config setting (swappable in Project Settings); do not edit GCN_Hit / GCN_Block / GCN_Parry graphs.
- Effect settings that gain new picks are `TSoftObjectPtr<UFXSystemAsset>` (Niagara or Cascade).
- Random sound choice never plays the same entry twice in a row.
- Player character stays silent (voices are enemies only, as today).
- Never commit `Content/`, `Config/DefaultEditor.ini`, `Config/DefaultInput.ini`. Commit only on the user's approval.
- Header changes → full build with the SoulsLike editor closed (window title "SoulsLike - Unreal Editor"); no headless asset edits while it is open.
- Comments in Turkish, matching the codebase.

## Review Focus

1. A settings entry left empty or pointing at a deleted asset (`None`, bad path) → no crash, that layer just doesn't play. (Task 1 test: `SpawnAt` with null returns null.)
2. A set with one sound → no-repeat rule still returns index 0, not an out-of-range index. (Task 1 test.)
3. A voice set with one category empty (e.g. boss has no Death) → falls back to the global list for that category only. (Task 2 test.)
4. A non-boss heavy attack, or a boss light attack → no ground effect. (Task 1 test.)
5. A guard break (it also fires the Block cue) → gets the block clang, not the parry clang; a parry never gets the block clang. (Task 3: by construction, review by reading.)

---

### Task 1: Feedback helper and the new settings

**Files:**
- Create: `Public/Combat/SLFeedbackFX.h`, `Private/Combat/SLFeedbackFX.cpp`
- Modify: `Public/Combat/SLCombatFeelSettings.h` (Impact, Parry sections; new Block and Boss sections)
- Modify: `Private/Combat/SLCombatComponent.cpp` (`PlaySwingSound`, `PlayVoice`, `PlayHitImpact` use the helper)
- Modify: `Private/Abilities/SLDashAbility.cpp` (`SpawnDust` uses `SpawnAt`)
- Test: `Private/Tests/SLFeedbackFXTest.cpp`

**Interfaces:**
- Produces (namespace `SLFeedbackFX`, all `SOULSLIKE_API`):
  - `int32 PickNoRepeat(int32 Count, int32 LastIndex, int32 Roll)` — `INDEX_NONE` if `Count <= 0`; else `Roll` clamped to `[0, Count-1]`, bumped to `(Roll+1) % Count` when it equals `LastIndex` and `Count > 1`.
  - `USoundBase* LoadNoRepeat(const TArray<TSoftObjectPtr<USoundBase>>& Sounds, int32& InOutLastIndex)` — random roll through `PickNoRepeat`, updates the index, loads; null when empty.
  - `bool ShouldPlayHeavyGround(bool bAttackerIsBoss, ESLAttackType AttackType)` — true iff boss and `Heavy`. (All five `ESLHitResult` values count as contact.)
  - `UFXSystemComponent* SpawnAt(const UObject* WorldContext, UFXSystemAsset* Effect, const FVector& Location, const FRotator& Rotation, float Scale)` — Niagara via `UNiagaraFunctionLibrary::SpawnSystemAtLocation`, Cascade via `UGameplayStatics::SpawnEmitterAtLocation`; null for null effect / world.
- Produces (settings, all `Config, EditAnywhere`):
  - `HitImpactEffect` → `TSoftObjectPtr<UFXSystemAsset>`; `ParrySpark` → `TSoftObjectPtr<UFXSystemAsset>`
  - Parry: `TSoftObjectPtr<UFXSystemAsset> ParryRingEffect`, `float ParryRingScale = 1`, `TArray<TSoftObjectPtr<USoundBase>> ParryClangSounds`, `float ClangVolume = 1`
  - Block: `TArray<TSoftObjectPtr<USoundBase>> BlockClangSounds`
  - Boss: `TSoftObjectPtr<UFXSystemAsset> BossHeavyGroundEffect`, `float BossHeavyGroundScale = 1`

- [ ] **Step 1: Write the failing tests** in `SLFeedbackFXTest.cpp` (prefix `SoulsLike.Feedback.`):
  - `Pick.EmptyIsNone`: `PickNoRepeat(0, INDEX_NONE, 0) == INDEX_NONE`
  - `Pick.SingleSoundStillPlays`: `PickNoRepeat(1, 0, 0) == 0`
  - `Pick.NeverRepeats`: `PickNoRepeat(3, 1, 1) == 2`; `PickNoRepeat(3, 2, 2) == 0`; `PickNoRepeat(3, 1, 0) == 0`
  - `Ground.OnlyBossHeavy`: `(true, Heavy)` true; `(true, Light)` false; `(false, Heavy)` false
  - `Spawn.NullEffectIsSafe`: `SpawnAt(nullptr, nullptr, FVector::ZeroVector, FRotator::ZeroRotator, 1.f) == nullptr`
- [ ] **Step 2: Build** (PowerShell, editor closed) — Expected: compile fails, `SLFeedbackFX.h` not found.
- [ ] **Step 3: Implement** the helper and the settings changes above. Refactor `PlaySwingSound` and `PlayVoice` to `LoadNoRepeat` (keep their existing index members); `PlayHitImpact` and `SpawnDust` to `SpawnAt`. Hit impact rotation and scale logic unchanged.
- [ ] **Step 4: Build and run** `Automation RunTests SoulsLike` — Expected: build succeeds; all `SoulsLike.*` tests `Result={Success}` in `Saved/Logs/SoulsLike.log` (existing ini path `NS_SpeedHit`/`NS_Strong_Spark` still load as `UFXSystemAsset`).
- [ ] **Step 5: Commit** (only on the user's approval at the end; otherwise leave staged for the final commit).

### Task 2: Voice sets

**Files:**
- Create: `Public/Combat/SLVoiceSet.h`, `Private/Combat/SLVoiceSet.cpp`
- Modify: `Public/Characters/SLEnemyCharacter.h` (`VoiceSet` property + getter)
- Modify: `Private/Combat/SLCombatComponent.cpp` (`PlayVoice` resolves through the set)
- Modify: `Public/Combat/SLFeedbackFX.h/.cpp` (resolver)
- Test: `Private/Tests/SLFeedbackFXTest.cpp`

**Interfaces:**
- Consumes: `LoadNoRepeat` (Task 1).
- Produces:
  - `UCLASS(BlueprintType) class SOULSLIKE_API USLVoiceSet : public UPrimaryDataAsset` with `UPROPERTY(EditAnywhere, Category="Voice") TArray<TSoftObjectPtr<USoundBase>> Attack, Pain, Death;` and `const TArray<TSoftObjectPtr<USoundBase>>& Get(ESLVoice Voice) const`.
  - `ASLEnemyCharacter`: `UPROPERTY(EditDefaultsOnly, Category="Voice") TObjectPtr<USLVoiceSet> VoiceSet;` and `const USLVoiceSet* GetVoiceSet() const`.
  - `SLFeedbackFX::ResolveVoice(const USLVoiceSet* Set, ESLVoice Voice, const USLCombatFeelSettings* Global)` → `const TArray<TSoftObjectPtr<USoundBase>>&`: the set's list if the set exists and that list is non-empty, else the global list (`AttackVoiceSounds` / `PainVoiceSounds` / `DeathVoiceSounds`).

- [ ] **Step 1: Write the failing tests** (`SoulsLike.Feedback.Voice.`):
  - `NoSetUsesGlobal`: `&ResolveVoice(nullptr, ESLVoice::Pain, Global) == &Global->PainVoiceSounds`
  - `SetWins`: `NewObject<USLVoiceSet>()` with one Attack entry → `&ResolveVoice(Set, Attack, Global) == &Set->Attack`
  - `EmptyCategoryFallsBack`: same set → `&ResolveVoice(Set, Death, Global) == &Global->DeathVoiceSounds`
- [ ] **Step 2: Build** — Expected: compile fails (`USLVoiceSet` / `ResolveVoice` unknown).
- [ ] **Step 3: Implement**; `PlayVoice` gets the set via `Cast<ASLEnemyCharacter>(GetOwner())`. Cooldown, chances and pitch unchanged.
- [ ] **Step 4: Build and run tests** — Expected: all `SoulsLike.*` green.

### Task 3: Parry, block and boss-heavy layers in the attack

**Files:**
- Modify: `Public/Abilities/SLMeleeAttackAbility.h` (private: `PlayParryFeedback` non-const, new `PlayBlockFeedback(const FHitResult&)`, `PlayHeavyGround(const ASLCharacterBase* Defender) const`, `int32 LastParryClang = INDEX_NONE`, `int32 LastBlockClang = INDEX_NONE`)
- Modify: `Private/Abilities/SLMeleeAttackAbility.cpp` (hit resolution ~lines 255–345, `PlayParryFeedback` ~700)

**Interfaces:**
- Consumes: `SpawnAt`, `LoadNoRepeat`, `ShouldPlayHeavyGround` (Task 1); settings from Task 1.

- [ ] **Step 1: Write the failing test** `SoulsLike.Feedback.Settings.LayersAssigned` (in `SLFeedbackFXTest.cpp`) against `GetDefault<USLCombatFeelSettings>()`:
  - `ParryRingEffect`, `BossHeavyGroundEffect` not null; `ParryClangSounds.Num() >= 2`; `BlockClangSounds.Num() >= 2`; no entry in both clang lists; `HitImpactEffect` path contains `P_Kwang_Sword_Impact`; `ParrySpark` path contains `P_ImpactSpark`; `AttackVoiceSounds`, `PainVoiceSounds`, `DeathVoiceSounds` non-empty.
- [ ] **Step 2: Run** — Expected: FAIL (ini has none of these yet).
- [ ] **Step 3: Set the picks** in `Config/DefaultGame.ini` `[/Script/SoulsLike.SLCombatFeelSettings]`:
  - `HitImpactEffect=/Game/ParagonKwang/FX/Particles/Abilities/Sword/FX/P_Kwang_Sword_Impact.P_Kwang_Sword_Impact`
  - `ParrySpark=/Game/InfinityBladeEffects/Effects/FX_Combat_Base/Impact/P_ImpactSpark.P_ImpactSpark`, `ParrySparkScale=1.0`
  - `ParryRingEffect=/Game/FXVarietyPack/Particles/P_ky_shotShockwave.P_ky_shotShockwave`
  - `BossHeavyGroundEffect=/Game/RPGEffects/ParticlesNiagara/Warrior/HeavyImpact/NS_Warrior_HeavyImpact.NS_Warrior_HeavyImpact`
  - `+ParryClangSounds=` METALLIC_01, 04, 07; `+BlockClangSounds=` METALLIC_12, 15, 18 (`/Game/METALLIC/CUES/METALLIC_NN_Cue.METALLIC_NN_Cue`) — split by number, flagged for the user to audition.
  - Global voices from `/Game/HumanVocalizations/HumanMaleA/Cues/`: Attack = `voice_male_effort_grunt_01..06_Cue`, Pain = `voice_male_grunt_pain_01..06_Cue`, Death = the pack's `grunt_pain_death` cues.
- [ ] **Step 4: Wire the layers:**
  - `PlayParryFeedback`: spark (`SpawnAt`, `ParrySparkScale`) + ring (`ParryRingScale`, rotation from impact normal) + current `ParrySound` + one `ParryClangSounds` pick at `ClangVolume`.
  - `PlayBlockFeedback`: one `BlockClangSounds` pick at the impact point. Called in the `Blocked` and `GuardBroken` branches (after the cue).
  - `PlayHeavyGround`: if `ShouldPlayHeavyGround(Avatar is ASLEnemyCharacter && IsBoss(), AttackType)`, `SpawnAt` at the defender's capsule bottom, facing the defender's rotation, `BossHeavyGroundScale`. Called once in each of the four contact branches (Blocked, Parried, GuardBroken, Hit) — not on the lethal finisher path.
- [ ] **Step 5: Build and run tests** — Expected: all green including `Settings.LayersAssigned`.

### Task 4: Content — boss voice and red Iai (headless, editor closed)

**Files (Content, not committed):**
- Create: `/Game/SoulsLike/Audio/Voice/DA_Voice_Boss` (`USLVoiceSet`): Attack = `Greystone_Effort_Attack`, `Greystone_Effort_Swing`, `Greystone_Effort_Ability_Primary`; Pain = `Greystone_Effort_Pain`, `Greystone_Effort_PainHeavy`; Death = `Greystone_Effort_Death`, `Greystone_Death` (all `/Game/ParagonGreystone/Audio/Cues/`).
- Modify: `BP_SLEnemy_Swordsman` CDO `VoiceSet = DA_Voice_Boss`.
- Modify: `GA_Boss_Iai` CDO `SkillSlashEffect = /Game/Hack_And_Slash_FX/VFX_Niagara/Slashes/NS_Demon_Slash` (if it is not a `UNiagaraSystem`, ledger a ruling and leave the slash as is).
- Test: `Private/Tests/SLFeedbackFXTest.cpp`

- [ ] **Step 1: Write the failing test** `SoulsLike.Feedback.Content.BossVoiceAndIai`: load `BP_SLEnemy_Swordsman` generated class CDO → `GetVoiceSet()` named `DA_Voice_Boss` with Attack, Pain, Death each non-empty; load `GA_Boss_Iai` generated class CDO (`USLSkillAbility`) → `SkillSlashEffect` name `NS_Demon_Slash`. (Add a public getter `GetSkillSlashEffect()` if the member is protected.)
- [ ] **Step 2: Run** — Expected: FAIL.
- [ ] **Step 3: Headless Python** creates the data asset and sets both CDOs; save with `only_if_is_dirty=False`.
- [ ] **Step 4: Verify in a fresh run** — run the tests again in a new editor process. Expected: all `SoulsLike.*` green.

### Final

- [ ] Whole-branch review (fresh reviewer, most capable model); one TDD fix pass for Critical/Important.
- [ ] In-game checklist for the user: parry vs block by ear and eye; hit flash on enemies; boss heavy on block/parry shows ground crack; boss grunts differ from regular enemies; Iai slash red; audition METALLIC picks.
- [ ] Commit on the user's approval: Source, DefaultGame.ini, docs only.
