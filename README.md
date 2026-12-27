# SoulsLike

A third-person sword combat prototype in **Unreal Engine 5.8 and C++**: one player, enemies that read your attacks, and a two-phase boss. It is a vertical slice focused on how melee combat feels. There is no inventory, levelling or open world.

![Boss fight: parries, a red attack and the finishing blow](docs/media/boss-fight.webp)

![Unreal Engine 5.8](https://img.shields.io/badge/Unreal%20Engine-5.8-0E1128?logo=unrealengine)
![C++](https://img.shields.io/badge/C%2B%2B-gameplay-00599C?logo=cplusplus)

> **This repository contains source code, config and design documents only.** Animations, characters, effects and sounds come from licensed asset packs and cannot be redistributed, so a fresh clone compiles but has no playable level.

## Combat

**Sha Chi** is the resource both sides fight over. The player spends it on blocks and special skills, and earns it back with hits, parries and well-timed dodges. The boss loses it when you block, parry or evade. At zero the boss is stunned while its bar refills, and your hits deal extra damage.

**The colour of an attack tells you the answer.** Only the last hit of an attack carries the colour:

| Flash | Meaning | Best answer |
|---|---|---|
| None | Ordinary hit | Block, parry or dodge |
| Blue | Parry opportunity | A parry drains a large amount of Sha Chi and staggers the attacker |
| Red | Cannot be parried | A perfect dodge launches an automatic counter; a block holds and briefly staggers the attacker |

**The boss** chains attacks into authored strings, each ending in an opening you can punish. At 70% health it moves to phase two. Its moves include summoned flying swords, a leaping slam and retreating hops.

**The player** has light chains with special finishers, heavy attacks, a dash that chains into a roll, a gap-closing leap slash, and a cinematic fatal attack on the killing blow.

### Controls

| Input | Action |
|---|---|
| `W` `A` `S` `D` / mouse | Move / look |
| Left mouse | Light attack; keep clicking to continue the chain |
| `F` | Heavy attack; press three times quickly for a chain skill |
| Right mouse | Hold to block, time the press to parry |
| Right mouse + `F` | Skill 1 |
| Right mouse + left mouse | Skill 2 |
| `Left Shift` | Dash; press again right away to roll |
| Middle mouse | Lock on |

## How it is built

- **Gameplay Ability System.** Attacks, blocks, dodges, counters and finishers are gameplay abilities. Health, stamina, guard and focus are attributes. Gameplay tags describe state such as `State.Parrying` or `State.Staggered`.
- **Data-driven attacks.** A new attack is an ability Blueprint with montages and per-step damage, hit stop and warp distance. Boss strings (`USLMoveSet`), enemy temperament (`USLEnemyPersonality`), effect colours (`USLEffectTheme`) and voices (`USLVoiceSet`) are data assets.
- **Swept weapon traces.** The blade is sampled at several points and swept between frames, with an extra arc test, so fast swings do not pass through a target.
- **Motion warping that aims at the hit.** Root motion between the end of the warp and the moment of impact is compensated, so spinning attacks still land facing the target.
- **StateTree plus a combat brain.** StateTree handles the flow. `USLEnemyBrainComponent` chooses attacks and reacts to the player's wind-up with a delay instead of reading input. An attack token limits how many enemies can attack at once.
- **Fairness checks.** Enemies log a warning when an opening attack's wind-up is too short to react to.
- **Rules as plain functions.** Decisions such as boss pacing, dodge windows and hit polish live in small functions that can be tested without a running game.

### Source layout

```
Source/SoulsLike/
  Public/, Private/
    Abilities/     Attacks, block, dash, counters, finisher, boss skills
    AI/            Enemy brain, StateTree tasks, boss phases, attack tokens
    Animation/     Anim instance and notifies (weapon trace, gameplay events)
    Camera/        Follow and lock-on camera rig
    Characters/    Shared character, player, enemy
    Combat/        Weapon traces, hit feedback, projectiles, music, cinematics
    Core/          Game mode and player controller
    Editor/        Helpers for content scripts
    Environment/   Rain
    UI/            Player HUD, boss bar, enemy status, lock-on dot
  Private/Tests/   Automation tests
```

Larger classes are split across several `.cpp` files by responsibility. For example, `USLMeleeAttackAbility` lives in `SLMeleeAttackAbility.cpp`, `SLMeleeAttackHit.cpp`, `SLMeleeAttackTiming.cpp` and `SLMeleeAttackWarp.cpp`.

Good places to start reading:

- [`SLCharacterHit.cpp`](Source/SoulsLike/Private/Characters/SLCharacterHit.cpp): how a hit becomes a block, parry, guard break or damage
- [`SLMeleeAttackHit.cpp`](Source/SoulsLike/Private/Abilities/SLMeleeAttackHit.cpp): what each of those results feels like
- [`SLEnemyBrainReading.cpp`](Source/SoulsLike/Private/AI/SLEnemyBrainReading.cpp): how enemies respond to the player

Code comments and most design documents are in Turkish.

## Building

You need Unreal Engine 5.8 and Visual Studio 2022 or Rider with the C++ game development tools, on Windows.

1. Clone the repository.
2. Right-click `SoulsLike.uproject` and choose **Generate Visual Studio project files**.
3. Build the `SoulsLikeEditor` target in the `Development` configuration.

The editor will report missing assets, because `Content/` is not included.

## Tests

The project has about 250 automation tests covering combat rules, boss behaviour and content. In the full project, run them from **Tools > Session Frontend > Automation** with the `SoulsLike` filter, or from PowerShell:

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\SoulsLike.uproject" "-ExecCmds=Automation RunTests SoulsLike;Quit" -unattended -nullrhi -nosplash -log
```

Tests that check montages, abilities or maps need the asset packs and fail in a fresh clone.

## Console commands

| Command | Effect |
|---|---|
| `SL.Debug.InfiniteFocus 0` | Makes skills cost Sha Chi (it is unlimited by default for testing) |
| `SL.Boss.Phase 2` | Moves the boss to phase two |
| `SL.Boss.TestString <name>` | Makes the boss repeat one attack string |
| `SL.Debug.Boss 1` | Shows the current string, phase and opening above the boss |
| `SL.AI.Debug 1` | Draws enemy movement mode and distance |
| `SL.AI.MaxAttackers <n>` | Sets how many enemies can attack at once |
| `SL.Magnet.Debug 1` | Draws the attack target and warp point |
| `sl.DebugWeaponTrace 1` | Draws blade traces and logs hits |

## Design documents

- [Attack catalogue](docs/combat/2026-11-26-attack-catalog.md)
- [Design specs](docs/superpowers/specs)
- [Implementation plans](docs/superpowers/plans)

## License

No open-source license has been chosen, so all rights are reserved. Third-party assets belong to their respective owners.
