# Boss skill: Flying swords + air slam (PBZ Zuo Shang style)

Status: approved 2026-12-03 (counter is automatic, per user)

## Intent
The boss gets a ranged pressure skill that tests your reaction, followed by an air slam that rewards parry.
Everything stays inside the boss's red-black theme.

## What the player experiences
1. **Opening the distance.** The boss hops back with the new retreat hop until it is about 8–10 m away.
2. **Swords.** Five red-black swords appear one by one in an arc above the boss's head, each with a short flash.
   - They fly at the player one after another, about 0.35 s apart, heading for your position at that moment.
   - **Dodge:** the sword passes by.
   - **Block:** the sword shatters, with a clang and sparks. Five blocks in a row make a rhythmic "ting-ting-ting".
   - **Hit:** you take light damage and a hit reaction.
3. **Air slam** (AS_1Hand_Base_Skill_3, in three parts):
   - **3_1 – rise.** The boss leaps off the ground and its sword glows red.
   - **3_2 – pause.** It freezes in the air for about 0.25 s with a **blue** glint, meaning "you can parry this". The current telegraph system is reused here.
   - **3_3 – dive.** It drops fast toward you. On landing comes a ground impact that is not too strong but effective: Countess ground effect, a deep thud and a light camera shake.
4. **Parry counter.**
   - Parry the dive and the boss **staggers** for a short time.
   - Your character **automatically** does an **air sword attack** (a jump-attack animation); no button press needed (user decision).
   - A **slash** flies from your blade at the boss and deals damage. It uses your own colour (blue-white), in contrast with the boss.
   - If you mistime the parry, the dive hits you hard.

## Approaches
- **A (chosen): swords as actual projectiles.** Each sword is a projectile actor carrying the boss's own sword mesh with a red trail. Block, dodge and hit go through the existing combat rules (block/parry/i-frames). It reads clearly and is testable.
- B: a single visual effect only (Countess AimingSwords). It is cheap, but you can't block the swords one by one, so the sequential "ting" sound is lost.
- C: the boss teleports and throws swords. Further from what you asked for.

## Decisions (my call — can be corrected)
- Sword count 5, interval 0.35 s, each sword's damage about 40 % of a light attack.
- Blocking costs guard (as usual); parrying a sword works like a normal parry.
- The skill is chosen only at range (more than 6 m), with a 20 s cooldown, in phases 1 and 2.
- Counter starts automatically right after the parry. Damage is about 1.5× a heavy attack. The boss staggers for about 1.2 s.

## Not in scope
- The swords don't track your movement (straight lines only).
- Normal enemies don't get this skill.
