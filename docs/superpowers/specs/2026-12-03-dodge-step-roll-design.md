# Dodge: short step, then roll (design)

Date: 2026-12-03 · Status: approved by the user ("Approve") · Size: small change

## Why
In play, the player's dodge (Space) feels unlike Phantom Blade Zero. It throws the
character 3.5 m in 0.18 s (about 19 m/s), which reads as a teleport, and the three
ghost copies it leaves behind look bad. PBZ's evasion is a short, quick step left,
right or back, with an occasional roll. The goal is the best feel we can get from
assets already in the project, inside a fast, continuous fight.

## Goals
- Space = a short, quick step in the input direction (about 1.8 m over 0.15 s).
  While locked on the player keeps facing the target, so left and right are side steps.
- Pressing Space again right after a step = a roll in the same direction (about 3 m).
  Chain: step → roll. After a roll the next press is a step again (no roll → roll).
- No direction input = a short back step (as today).
- No ghost copies on the step or the roll. Instead, a short dust puff at the feet and a
  light speed trail.
- Unchanged: invulnerability on both moves, perfect dodge (moving behind the attacker)
  on both, and the dash attack right after a step.

## Non-goals
- New animations or Fab purchases. The 8-way step montages (`AM_1H_Dash_*`) and roll
  montages (`AM_1H_Roll_*`) are already in the project.
- Changing enemy dodges, stamina or costs.
- The perfect-dodge ghost left at the old position stays for now (it marks the
  teleport); revisit after play-testing.

## Anti-goals
- A dodge that still covers so much ground it reads as a teleport.
- A roll the player can never reach mid-fight (this is why the lock-on-based choice
  was dropped; see Approaches).

## Approaches
1. **Second press chains into a roll (picked).** One key; the step is the default, the
   roll comes when you need distance. Matches PBZ's "mostly steps, sometimes a roll".
2. Lock-on decides: always step while locked on, always roll when not. Rejected: in a
   boss fight you are always locked on, so the roll is unreachable.
3. Tap = step, hold = roll. Rejected: hold adds input delay to the most time-critical
   button.

## Design
- `USLDashAbility` keeps doing the movement with a root-motion force (the animation is
  only visual). It gets a second mode, roll, chosen when the ability is activated within
  a short window after a step (during the step's recovery or up to ~0.25 s after it ends).
  The per-actor ability instance remembers what the last move was and when it ended.
- New tuning in Project Settings → SoulsLike Combat Feel → Dash (all config):
  step distance 180, step duration 0.15, roll distance 300, roll duration 0.40,
  roll invulnerable time 0.30, roll chain window 0.25, montage rates for each, a dust
  effect (any Niagara or Cascade asset; default the TrailPack's `P_SpeedDust`) and
  ghost count 0. Values are starting points for play-testing.
- The roll uses 8 directional roll montages in the same index order as the step
  montages; the GA_1H_Dash Blueprint gets them assigned headlessly.
- A press during a step must reach the ability (retrigger or the input buffer), so the
  chain works without frame-perfect timing.

## Left to the builder
- Exact pure-rule seam for tests (e.g. a function that decides step vs roll from the last
  move, its end time and now), and where the dust spawns (feet, both moves).
- Whether the speed trail reuses the existing weapon trail or a separate effect.
