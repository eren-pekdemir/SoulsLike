# Swordsman Boss Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Turn `BP_SLEnemy_Swordsman` into the game's only boss: attack strings with designed openings, enemy versions of Flurry/Iai, two phases, hyper armor, non-lethal execution, a boss bar and restart on death.

**Architecture:** Built on the existing enemy stack (USLEnemyBrainComponent + StateTree task FSLMeleeAttackTask + GAS abilities). Pure decision math lives in a small stateless `SLBossRules` namespace covered by UE automation tests. Strings come from a `USLMoveSet` DataAsset; the brain picks strings and owns phase/opening state; the task executes them. Content is configured headlessly by Python with the editor closed.

**Tech Stack:** UE 5.8 C++, GAS, StateTree, UMG built in code, UE Automation (`IMPLEMENT_SIMPLE_AUTOMATION_TEST`), editor Python.

**Spec:** `docs/superpowers/specs/2026-12-03-swordsman-boss-design.md`

## Global Constraints

- Existing normal enemies must behave exactly as today when `MoveSet` is empty and `bHyperArmor` is false.
- Player skills keep today's behaviour: `bUsesFocus = true`, `bInvulnerable = true` are the defaults.
- MinFairWindup 0.4 s: no boss link may have a shorter visible windup.
- Never commit `Content/`, `Config/DefaultEditor.ini`, `Config/DefaultInput.ini`. Commit only after the user approves; author email `76547961+eren-pekdemir@users.noreply.github.com`; no Co-Authored-By line.
- Header changes need a full build with the editor closed: `Engine\Build\BatchFiles\Build.bat SoulsLikeEditor Win64 Development -Project="<uproject>" -WaitMutex`.
- Headless asset edits only while the SoulsLike editor is closed; save with `save_asset(path, only_if_is_dirty=False)` and verify in a separate run.
- Unity build: helper names in anonymous namespaces must be unique per file.
- Comments in Turkish, like the rest of the codebase.

## Review Focus

1. **Boss dies from damage that also crosses 50 %** (one big hit 55 % → 0 %): death wins, no phase shift starts on a dead boss. → Task 1 test `PhaseShiftNotOnLethal`, Task 6 guard.
2. **Phase shift while a string/token is held**: token must be released and the task must exit cleanly, no stuck `State.Opening`. → Task 6 step.
3. **Player dies mid-string or during the opening**: boss stops, no new string, restart still fires. → Task 4 (target-dead exit) and Task 8.
4. **Execution on a boss at low health** (health ≤ finisher damage): must kill with the death montage, not leave a 0-HP boss standing. → Task 1 test `FinisherKillsWhenLow`.
5. **Normal enemies (Bandit) unchanged**: empty MoveSet path and no hyper armor. → Task 3 test `LegacyAttacksPathWhenNoMoveSet`, Task 10 checklist.

---

### Task 1: Boss rules + automation test harness

**Files:**
- Create: `Source/SoulsLike/Public/AI/SLBossRules.h`, `Source/SoulsLike/Private/AI/SLBossRules.cpp`
- Create: `Source/SoulsLike/Private/Tests/SLBossRulesTest.cpp`

**Interfaces:**
- Produces (namespace `SLBossRules`, all pure, no UObject access):
  - `struct FStringCandidate { int32 Index; float MinRange; float MaxRange; float Weight; float CooldownUntil; uint8 PhaseMask; };`
  - `int32 ChooseString(const TArray<FStringCandidate>& Candidates, float Distance, float Now, int32 Phase, int32 LastIndex, float RepeatPenalty, float MaxApproach, float Roll01);` — weighted pick; filters by phase bit (`1 << (Phase-1)`), cooldown, `MinRange <= Distance <= MaxRange + MaxApproach`; out-of-range-but-approachable weight ×0.5; `LastIndex` weight ×RepeatPenalty when >1 candidate; returns INDEX_NONE if none.
  - `float OpeningDuration(float OpeningTime, float WhiffBonus, bool bWhiffed, int32 Phase, float Phase2Scale);` — phase 2 scales OpeningTime only (not the bonus).
  - `bool ShouldStartPhaseShift(float OldHealth, float NewHealth, float MaxHealth, float Threshold, bool bAlreadyShifted);` — true only when crossing from above to ≤ threshold, NewHealth > 0, not already shifted.
  - `float FinisherDamage(float MaxHealth, float Fraction);` and `bool FinisherIsLethal(float Health, float Damage);` (lethal when Health ≤ Damage).

- [ ] **Step 1: Write the failing tests** in `SLBossRulesTest.cpp`, category `SoulsLike.Boss.Rules`:
  - `ChooseString_FiltersPhase`: phase-2-only candidate never returned in phase 1 (any roll).
  - `ChooseString_RespectsCooldown`: candidate with `CooldownUntil = 10` not returned at `Now = 5`.
  - `ChooseString_RangeAndApproach`: `MaxRange 220`, `MaxApproach 350`: returned at 500, INDEX_NONE at 600.
  - `ChooseString_RepeatPenalty`: two equal-weight candidates, LastIndex = 0, penalty 0.35, Roll01 = 0.3 → returns 1.
  - `OpeningDuration_Values`: (1.0, 0.8, true, 1, 0.75) = 1.8; (1.0, 0.8, false, 2, 0.75) = 0.75; (1.0, 0.8, true, 2, 0.75) = 1.55.
  - `PhaseShiftNotOnLethal`: (400, 0, 600, 0.5, false) = false; (400, 250, 600, 0.5, false) = true; (400, 250, 600, 0.5, true) = false; (290, 250, 600, 0.5, false) = false.
  - `FinisherKillsWhenLow`: FinisherDamage(600, 0.3) = 180; FinisherIsLethal(180, 180) = true; FinisherIsLethal(181, 180) = false.
- [ ] **Step 2: Build (editor closed) and run; expect compile failure (missing header).**
  Run: `UnrealEditor-Cmd.exe "<uproject>" -ExecCmds="Automation RunTests SoulsLike.Boss;Quit" -unattended -nullrhi -nop4 -nosplash -log`
- [ ] **Step 3: Implement `SLBossRules`** per the signatures above.
- [ ] **Step 4: Build and run the tests.** Expected in log: every `SoulsLike.Boss.Rules.*` line `Result={Success}`.
- [ ] **Step 5: Commit (after user approval)** — `test: boss rules and automation harness`.

### Task 2: Ability flags — enemy skills, unblockable, contact tracking

**Files:**
- Modify: `Public/Abilities/SLSkillAbility.h`, `Private/Abilities/SLSkillAbility.cpp`
- Modify: `Public/Abilities/SLMeleeAttackAbility.h`, `Private/Abilities/SLMeleeAttackAbility.cpp`
- Modify: `Private/Characters/SLCharacterBase.cpp` (`ResolveHit`), `Public/Characters/SLCharacterBase.h`

**Interfaces:**
- Produces:
  - `USLSkillAbility`: `UPROPERTY(EditDefaultsOnly, Category="Skill") bool bUsesFocus = true;` `bool bInvulnerable = true;` (rename the existing private runtime flag to `bInvulnerableActive`). `CanActivateAbility` skips the Focus check and `ActivateAbility` skips spending when `!bUsesFocus`. `PlaySkillMoment` only when the avatar is player-controlled.
  - `USLMeleeAttackAbility`: `UPROPERTY(EditDefaultsOnly, Category="Attack") bool bUnblockable = false;` `bool IsUnblockable() const;` `bool HadContactThisActivation() const;` — set true on any resolved hit result (Hit, Blocked, Parried, GuardBroken, Knockdown); reset in ActivateAbility. Perfect-dodged / no trace hit = false.
  - `ASLCharacterBase::ResolveHit(AActor* Attacker, ESLAttackType Type, bool bUnblockable = false)`: when `bUnblockable`, skip parry and block → `ESLHitResult::Hit`. Caller in the melee ability passes `bUnblockable`.
- [ ] **Step 1: Write failing test** `SoulsLike.Boss.Abilities.SkillDefaults` in `Private/Tests/SLBossAbilityTest.cpp`: CDO of `USLSkillAbility` has `bUsesFocus == true` and `bInvulnerable == true`; CDO of `USLMeleeAttackAbility` has `bUnblockable == false` (expose via public getters `UsesFocus()`, `GrantsInvulnerability()`, `IsUnblockable()`).
- [ ] **Step 2: Build; expect compile failure.**
- [ ] **Step 3: Implement the flags and `ResolveHit` change.**
- [ ] **Step 4: Build, run `SoulsLike.Boss`; all pass.** Player Flurry/Iai in PIE still spend Focus and are invulnerable (quick manual check).
- [ ] **Step 5: Commit (after approval)** — `feat: enemy skill flags and unblockable attacks`.

### Task 3: Move set data + brain string selection, phase and opening state

**Files:**
- Create: `Public/AI/SLMoveSet.h`, `Private/AI/SLMoveSet.cpp`
- Modify: `Public/AI/SLEnemyBrainComponent.h`, `Private/AI/SLEnemyBrainComponent.cpp`
- Modify: `Public/SLGameplayTags.h`, `Private/SLGameplayTags.cpp` (add `State_Opening` "State.Opening", `Event_Boss_PhaseChange` "Event.Boss.PhaseChange")
- Test: `Private/Tests/SLMoveSetTest.cpp`

**Interfaces:**
- Consumes: `SLBossRules::ChooseString`, `OpeningDuration`.
- Produces:
  - `USTRUCT FSLStringLink { TSubclassOf<USLMeleeAttackAbility> Ability; int32 ComboSteps = 1; float Gap = 0.f; }` (all `EditAnywhere`).
  - `USTRUCT FSLAttackString { FName Name; TArray<FSLStringLink> Links; float MinRange = 0; float MaxRange = 220; float Weight = 1; float Cooldown = 0; uint8 PhaseMask = 0b01 (Bitmask meta); float OpeningTime = 0.8f; float WhiffOpeningBonus = 0.f; }` (all `EditAnywhere`).
  - `UCLASS USLMoveSet : UPrimaryDataAsset { UPROPERTY(EditAnywhere) TArray<FSLAttackString> Strings; UPROPERTY(EditAnywhere) float Phase2OpeningScale = 0.75f; }`
  - Brain (public): `bool HasMoveSet() const;` `int32 ChooseString(float Distance) const;` `const FSLAttackString* GetString(int32 Index) const;` `void NotifyStringStarted();` `void BeginOpening(int32 StringIndex, bool bWhiffed);` `bool IsInOpening() const;` `void NotifyStringFinished(int32 StringIndex);` (cooldown + next attack time, no ChainAttackChance) `int32 GetPhase() const;` `void SetPhase(int32 NewPhase);` (swaps to `Personality2` when 2).
  - Brain properties: `UPROPERTY(EditDefaultsOnly, Category="Brain|Boss") TObjectPtr<USLMoveSet> MoveSet;` `TObjectPtr<USLEnemyPersonality> Personality2;`
  - Opening: `BeginOpening` adds loose tag `State.Opening` and sets an end time; Tick removes it when expired. `WantsToAttack` returns false during opening. `UpdateReading` must not start a reaction while `bAttacking || IsInOpening()` (the string is committed — spec §5.10).
  - `WantsToAttack` uses strings when `HasMoveSet()`, otherwise today's `Attacks` path unchanged.
- [ ] **Step 1: Write failing tests** (`SoulsLike.Boss.MoveSet`): `LegacyAttacksPathWhenNoMoveSet` — a brain with `Attacks` set and no MoveSet: `HasMoveSet()==false`, `ChooseString(100)==INDEX_NONE`. `MoveSetDefaults` — new `FSLAttackString` has PhaseMask 1, OpeningTime 0.8; `USLMoveSet` CDO `Phase2OpeningScale == 0.75`.
- [ ] **Step 2: Build; expect failure.**
- [ ] **Step 3: Implement** types, tags, brain functions (brain builds `FStringCandidate` array and calls `SLBossRules::ChooseString` with `FMath::FRand()`).
- [ ] **Step 4: Build, run `SoulsLike.Boss`; all pass.**
- [ ] **Step 5: Commit (after approval)** — `feat: move set strings and boss brain state`.

### Task 4: StateTree task executes strings

**Files:**
- Modify: `Public/AI/SLMeleeAttackTask.h`, `Private/AI/SLMeleeAttackTask.cpp`

**Interfaces:**
- Consumes: brain functions from Task 3; `USLMeleeAttackAbility::HadContactThisActivation()` (Task 2); `SLGameplayTags::State_Window_Cancel`.
- Produces: `ESLAttackPhase` gains `Gap` and `Opening`. Instance data gains `int32 StringIndex = INDEX_NONE; int32 LinkIndex = 0; bool bLastLinkContact = false;`.
- Behaviour (when `Brain->HasMoveSet()`; otherwise today's code path untouched):
  1. EnterState: `ChooseString`, acquire token, `NotifyStringStarted`, `LinkIndex = 0`, approach using the string's `MaxRange`.
  2. Attacking a link: same combo-input pumping with the link's `ComboSteps`. Link is done when the ability ends, **or** when `Gap == 0` for the next link and the owner has `State.Window.Cancel` (start next link immediately).
  3. Gap phase: face the target (rotate yaw toward it, interp speed 6), wait `Gap`, then next link (re-approach if out of the next ability's range — reuse `TickApproach` with string MaxRange).
  4. After the last link: record `bLastLinkContact`, call `Brain->BeginOpening(StringIndex, !bLastLinkContact)`, release token, phase `Opening`; return Succeeded when `!Brain->IsInOpening()`.
  5. ExitState: release token; `NotifyStringFinished` (string path) / `NotifyAttackFinished` (legacy path). Interruption by IsBusy (parry stagger, guard break) exits **without** an opening (spec §5.10).
  6. Target dead → Failed (Review Focus 3).
- [ ] **Step 1: Implement** the phases above.
- [ ] **Step 2: Build (editor closed).** Expected: `Result: Succeeded`.
- [ ] **Step 3: Run `SoulsLike.Boss` tests; all still pass.**
- [ ] **Step 4: PIE check with a temporary MoveSet** (done in Task 9 content; if Task 9 not yet run, defer to Task 10).
- [ ] **Step 5: Commit (after approval)** — `feat: string execution in melee attack task`.

### Task 5: Hyper armor and boss execution damage

**Files:**
- Modify: `Public/Characters/SLEnemyCharacter.h` / `.cpp`, `Private/Characters/SLCharacterBase.cpp` (hit-react send, `DieByFinisher` caller), `Public/Abilities/SLFinisherAbility.h` / `.cpp`

**Interfaces:**
- Consumes: `SLBossRules::FinisherDamage`, `FinisherIsLethal`.
- Produces:
  - `ASLCharacterBase`: `virtual bool HasHyperArmor() const { return false; }` checked before sending `Event.HitReact` (line ~69). Parry-recoil hit react (line ~156) also skipped when true; parry still staggers via the stagger window.
  - `ASLEnemyCharacter`: `UPROPERTY(EditDefaultsOnly, Category="Boss") bool bHyperArmor = false;` `UPROPERTY(EditDefaultsOnly, Category="Boss", meta=(ClampMin="0", ClampMax="1")) float BossFinisherDamageFraction = 0.f;` (0 = normal enemy, finisher kills) and `bool IsBoss() const { return BossFinisherDamageFraction > 0.f; }`.
  - `USLFinisherAbility::ActivateAbility`: if victim `IsBoss()` and not `FinisherIsLethal(Health, Damage)`: do **not** call `DieByFinisher`; play attacker montage only; at the entry's `ImpactTime` apply `Damage` through the existing damage GE path (so phase logic sees it). Victim stays in its current Down/Stagger state and recovers normally. Lethal → today's path.
- [ ] **Step 1: Write failing test** `SoulsLike.Boss.Character.Defaults`: `ASLEnemyCharacter` CDO has `bHyperArmor == false`, `IsBoss() == false`.
- [ ] **Step 2: Build; fail. Step 3: Implement. Step 4: Build + tests pass.**
- [ ] **Step 5: Commit (after approval)** — `feat: boss hyper armor and non-lethal execution`.

### Task 6: Phase component, phase-shift ability, debug cvars

**Files:**
- Create: `Public/AI/SLBossPhaseComponent.h`, `Private/AI/SLBossPhaseComponent.cpp`
- Create: `Public/Abilities/SLPhaseShiftAbility.h`, `Private/Abilities/SLPhaseShiftAbility.cpp`

**Interfaces:**
- Consumes: `SLBossRules::ShouldStartPhaseShift`, brain `SetPhase`, tag `Event_Boss_PhaseChange`, `USLCombatMomentSubsystem` (existing guard-break moment as the slow-mo/shake), `State_Invulnerable`.
- Produces:
  - `USLBossPhaseComponent`: `UPROPERTY(EditDefaultsOnly) float PhaseThreshold = 0.5f;` binds to the ASC Health attribute change delegate in BeginPlay; on `ShouldStartPhaseShift` (and owner not dead): cancel active melee abilities (`CancelAbilities` with tag `State.Attacking` owner), release attack token, refill Guard to MaxGuard, send `Event.Boss.PhaseChange` to self. If an execution is active on the boss (`State.Down` or finisher running), defer until the tag clears. `bool HasShifted() const;` `void ForcePhase2();`
  - `USLPhaseShiftAbility : USLGameplayAbility`: triggered by `Event.Boss.PhaseChange`; adds `State.Invulnerable`; plays `UPROPERTY Montage`; spawns `UPROPERTY TObjectPtr<UNiagaraSystem> WeaponAura` attached to the weapon mesh (kept for the rest of the fight); plays the guard-break moment; on end removes invulnerability and calls `Brain->SetPhase(2)`.
  - Console: `SL.Boss.Phase 2` → `ForcePhase2()` on all boss phase components; `SL.Debug.Boss 1` → brain draws string name, link, phase, opening time left above the boss (`DrawDebugString`).
- [ ] **Step 1: Implement component, ability, cvars. Step 2: Build. Step 3: Tests pass.**
- [ ] **Step 4: Commit (after approval)** — `feat: boss phase shift`.

### Task 7: Boss bar

**Files:**
- Create: `Public/UI/SLBossBarWidget.h`, `Private/UI/SLBossBarWidget.cpp`
- Modify: `Public/UI/SLPlayerHUDWidget.h` / `.cpp`, `Private/Characters/SLEnemyCharacter.cpp`

**Interfaces:**
- Produces:
  - `USLBossBarWidget : UUserWidget` built in code like `USLStatBarWidget`: name text, health `USLStatBarWidget` (size 600×10), guard bar below (600×4). `void SetBoss(ASLCharacterBase* Boss, const FText& Name);` reads ASC each tick; fades out when boss dies.
  - `USLPlayerHUDWidget`: bottom-centre slot holding a hidden `USLBossBarWidget`; `void ShowBossBar(ASLCharacterBase* Boss, const FText& Name);`
  - `ASLEnemyCharacter`: `UPROPERTY(EditDefaultsOnly, Category="Boss") FText BossName;` when `IsBoss()`: hide `StatusWidget` in BeginPlay; on brain `NotifyEngaged` first time, find the player HUD and call `ShowBossBar(this, BossName)`.
- [ ] **Step 1: Implement. Step 2: Build. Step 3: Commit (after approval)** — `feat: boss bar`.

### Task 8: Restart on player death

**Files:**
- Modify: `Public/Core/SLGameMode.h`, `Private/Core/SLGameMode.cpp`, `Private/Characters/SLPlayerCharacter.cpp` (`Die` override or hook)

**Interfaces:**
- Produces: `ASLGameMode::NotifyPlayerDied()`; `UPROPERTY(EditDefaultsOnly) float RestartDelay = 1.5f; float FadeTime = 1.0f;` — after `RestartDelay`, camera fade to black over `FadeTime` (`PlayerCameraManager->StartCameraFade`), then `UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)))`.
- [ ] **Step 1: Implement. Step 2: Build. Step 3: Commit (after approval)** — `feat: restart encounter on player death`.

### Task 9: Content setup (headless, editor closed)

**Files:**
- Create (scratchpad, not committed): `scripts/make_swordsman_boss.py`, `scripts/verify_swordsman_boss.py`

**Content produced (`/Game/SoulsLike/Enemies/...`):**
- `EnemyAbility/GA_Boss_Flurry` — duplicate of player `GA_1H_Skill_Flurry`; `attack_type LIGHT`, `b_uses_focus False`, `b_invulnerable False`.
- `EnemyAbility/GA_Boss_Iai` — duplicate of player `GA_1H_Skill_Iai`; `attack_type HEAVY`, `b_unblockable True`, focus/invuln off, warp max distance ~600 (property name per the melee ability).
- `EnemyAbility/GA_Boss_PhaseShift` — BP of `USLPhaseShiftAbility`; montage = a taunt/buff clip if the pack has one, else block-loop; WeaponAura = an existing red Niagara (pick from the bought VFX packs).
- `Boss/DA_MoveSet_Swordsman` — strings from spec §5.5 tables exactly (names, links, ranges, weights, cooldowns; PhaseMask 1 = F1 table, 2 = F2-only; F1 strings also mask 3 so they stay in phase 2). OpeningTime/WhiffBonus from §5.2 table.
- `Personality/DA_Personality_Swordsman_P1`, `_P2` — values from spec §5.6.
- `BP_SLEnemy_Swordsman`: MoveSet, Personality=P1, Personality2=P2, StartupAbilities += Flurry/Iai/PhaseShift, `b_hyper_armor True`, `boss_finisher_damage_fraction 0.3`, `boss_name "Kızıl Kılıç"`, MaxHealth/Health 600, MaxGuard/Guard 100 (via the existing init GE/attribute defaults the enemy uses), add `SLBossPhaseComponent`.
- [ ] **Step 1: Confirm the SoulsLike editor is closed** (window title check).
- [ ] **Step 2: Run make script; log shows `kaydet=True` for every asset.**
- [ ] **Step 3: Run verify script in a separate process; every field matches.**
- [ ] **Step 4: Fairness check:** PIE start prints no MinFairWindup warning for boss abilities; if one does, lower that ability's PlayRate and rerun Step 2–3.

### Task 10: In-game verification (user plays)

- [ ] Run spec §8 checklist 1–9 with `SL.Debug.Boss 1`.
- [ ] Review Focus items 1–5 (use `SL.Boss.Phase 2`, die mid-string, execute at low HP, fight a Bandit).
- [ ] Commit docs + code after user approval — `feat: Swordsman boss` (no Content).
