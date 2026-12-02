# Handoff: Dungeon Crawler Design Grilling Session

**Status:** Grilling complete and confirmed. Spec published as issue #1; 26 tickets published as sub-issues #2-#27 with native blocking edges. Next: start ticket 01 (#2) in orchestrator mode (see CLAUDE.md).
**Date:** 2026-11-30
**Method:** `mattpocock-skills:grilling`. We work through a design tree in rounds. Each round asks every question whose prerequisites are settled, numbered, with a recommended answer. "yes" accepts the recommendation. Don't write any code until the user confirms we have a shared understanding.

## How to resume

1. Re-invoke the grilling skill (`mattpocock-skills:grilling`).
2. Read this file, then ask the open questions listed below (full wording with a recommendation for each), and ask for answers by number.
3. When they answer, move each one into **Settled decisions**, work out which questions are now unblocked, and ask the next round. **Planned later rounds** lists the expected next topics.
4. Keep this file up to date after each round.

## Project facts

- Repo: `C:\Users\gotsa\source\repos\CppGame`. When the session started it was empty apart from a blank `CLAUDE.md` and an `.obsidian/` folder. There were no commits.
- Target: C++20, Visual Studio console app, **Windows only**.
- Goal: a learning project. Clean, idiomatic, multi-file modern C++ matters as much as the game.

## Original request

> A text adventure game in C++ (Visual Studio) with a text-based map, a dungeon crawl, multiple monster types, D&D-style mechanics, different weapons and gear, levelling up, and multiple dungeon floors.

## Settled decisions (Round 1)

| #   | Topic                           | Decision                                                                                                                                                                                            |
| --- | ------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Q1  | Interaction model               | **Roguelike grid.** An ASCII grid map, single-key movement, bump-to-attack.                                                                                                                         |
| Q2  | Turn structure                  | **Real-time.** Not turn-based.                                                                                                                                                                      |
| Q3  | Dungeon generation              | **Procedural** each run, with a seedable RNG.                                                                                                                                                       |
| Q4  | D&D faithfulness                | **Faithful 5e-lite.** Six ability scores and modifiers, d20 + mod vs AC, damage dice (e.g. `1d8+STR`), proficiency bonus, saving throws. Leave out reactions, concentration and conditions for now. |
| Q5  | Win/lose                        | **Endless, no final boss.** The exit of each floor leads to a newly generated, harder floor. Permadeath.                                                                                            |
| Q6  | Learning project / code quality | **Yes.** C++20, classes, smart pointers, STL, multiple files.                                                                                                                                       |
| Q7  | Platform                        | **Windows only, VS console app.** Colour is allowed. Q9 may change the "ANSI" part to the Win32 API.                                                                                                |

## Side discussion: frame flicker (explained to the user, no decision needed)

In real time the game redraws the full screen about 20 times per second. If we write characters straight to the console (ANSI), the user sees half-drawn frames and blank screens. That shows up as flicker and tearing. **Double buffering** fixes it: draw the whole frame into an off-screen `CHAR_INFO` buffer, then copy it to the console in one `WriteConsoleOutputW` call. The user saw this explained with a whiteboard analogy, and it is why Q9 recommends the Win32 API.

## Settled decisions (Round 2)

| #   | Topic | Decision |
| --- | ----- | -------- |
| Q8  | D&D in real time | **(b) Real-time exploration that switches to turn-based combat** when a monster detects the player. |
| Q9  | Rendering | **Win32 double buffering** (`CHAR_INFO` buffer + one `WriteConsoleOutputW` per frame). Replaces ANSI. |
| Q10 | Layout | **120x40 console.** Scrolling map viewport centred on the player (left), stats panel (right), message log with visible dice rolls (bottom). |
| Q11 | FOV / fog of war | **None.** No shadowcasting, no fog of war. (Round 3 Q23 confirms exactly what is visible.) |
| Q12 | Generation algorithm | **Three generators behind a pluggable `FloorGenerator` interface: BSP, room placement + MST, and cellular-automata caves.** **No hand-authored rooms, prefabs or maps.** |
| Q13 | Movement | **8 directions using WASD only.** No QEZXC diagonal keys. (Round 3 Q24 asks how diagonals are input.) |
| Q14 | Classes | **(a) Fighter, Rogue, Wizard, Cleric.** A spell system is in v1 scope. |
| Q15 | Races | **Human, Dwarf, Elf, Halfling**, each with stat bonuses + one trait. (Elf darkvision no longer means anything because there's no FOV; see Round 3 Q29.) |
| Q16 | Ability scores | **4d6 drop lowest.** |
| Q17 | Level cap | **Uncapped.** 5e curve for 1-20, smaller fixed rewards after 20. |
| Q18 | Difficulty scaling | **Depth rating** drives monster tiers, a stat boost on top, and loot tables. |
| Q19 | Persistence | **Graveyard / high-score file** (deepest floor, level, killer, seed). No saves mid-run. |

## Settled decisions (Round 3a)

| #    | Topic | Decision |
| ---- | ----- | -------- |
| Q12b | Loops | **Yes.** Add extra corridors (~15-25% of the possible adjacent links, tunable) after the BSP/MST tree. |
| Q20  | Combat trigger | **Detection radius + hidden line-of-sight check** (logic only). The player can start combat by attacking; attacking an unaware monster gives a surprise round. |
| Q21  | Combat turns | **5e:** initiative d20+DEX; movement up to speed (30 ft = 6 squares) + action + bonus action; every aware monster joins; combat ends when no aware hostiles remain. No reactions / opportunity attacks. |
| Q22  | Exploration | **Monsters wander/patrol on real-time timers;** when any monster detects the player, everything switches to turn-based mode. |
| Q23  | Visibility | **Reveal as you enter.** Areas are hidden until the player first enters them, then stay revealed. (Still no line-of-sight FOV. Q23b asks how this works for corridors and caves.) |
| Q24  | Diagonals | **WASD chords** (two keys within ~60 ms), the same in exploration and combat. |

## Settled decisions (Round 3b)

| #    | Topic | Decision |
| ---- | ----- | -------- |
| Q23b | Reveal rules | **Rooms revealed whole on entry; corridor/cave tiles revealed within ~3 squares as you walk.** Monsters/items show only in revealed areas; revealed areas stay revealed; monsters moving through them stay visible. |
| Q25  | Resting | **Short rest (hit dice) once per floor when no monster is aware; long rest (full HP + slots) automatically on descending.** |
| Q26  | Spell scope | **5e spell slots, cantrips + spell levels 1-3, data-driven.** Past level 20 only more slots/HP. |
| Q27  | Learning spells | **Wizard copies scrolls into a spellbook; Cleric knows the full cleric list up to their level.** |
| Q28  | Targeting | **No manual tile targeting.** The player selects a *target creature*; the spell hits that target, and area spells also hit the targets adjacent to it. (Q28b/Q28c settle the details.) |
| Q29  | Elf trait | **Keen Senses:** +2 detection range, easier surprise, reveal radius 5 instead of 3 in corridors/caves. |

## Settled decisions (Round 4)

| #    | Topic | Decision |
| ---- | ----- | -------- |
| Q28b | Target selection | **Tab / Shift+Tab cycles valid targets in range (nearest first)**, highlighted on the map and named in the log; Enter confirms, Esc cancels; last target remembered. |
| Q28c | Area spells | **Target + the 8 surrounding squares (3x3), friendly fire included.** One shape for every area spell. |
| Q30  | Stairs | **One down-stair per floor, in the room/region farthest from the start by path distance.** No going up; old floors discarded. |
| Q31  | Gear | **Slots: main hand, off hand (shield or light weapon), armour (light/medium/heavy + DEX caps), cloak, amulet, 2 rings.** 5e weapon properties: finesse, light, heavy, two-handed, versatile, ranged + ammo, reach. |
| Q32  | Inventory | **20 slots, consumables stack, no weight/encumbrance.** |
| Q33  | Magic items | **+1/+2/+3 cap; depth adds rarer properties (Flaming, Vampiric, Swift, ...) from depth-scaled loot tables, with more properties per item deeper down.** |

## Settled decisions (Round 5)

| #   | Topic | Decision |
| --- | ----- | -------- |
| Q34 | Monster AI | **Brute, Skirmisher, Caster archetypes + a "cowardly" flag (flees at low HP).** |
| Q35 | Tiers / roster | **Tier = 5e CR band, CR <= depth/2 (min 1/8).** Roster: T1 rat, kobold, goblin, skeleton; T2 orc, zombie, giant spider, gnoll; T3 ogre, ghoul, hobgoblin captain, cultist mage. Q18 stat boost beyond. |
| Q36 | Content data | **External JSON** (monsters, items, properties, spells, classes, races) via **nlohmann/json** from a **vcpkg manifest**, loaded into strongly typed structs. |
| Q37 | Gold / shops | **Gold drops; generated merchant room every 5th floor; gold counts in the graveyard score.** |
| Q38 | Identification | **None.** Properties shown on pickup. |
| Q39 | Class features | **No subclasses. 5e core features levels 1-5** (Fighter: Fighting Style, Second Wind, Action Surge, Extra Attack; Rogue: Sneak Attack, Cunning Action, Expertise; Wizard: Arcane Recovery; Cleric: Channel Divinity/Turn Undead) + ASIs; above 5, existing features scale. |

## Settled decisions (Round 6)

| #   | Topic | Decision |
| --- | ----- | -------- |
| Q40 | Exploration timing | **20 ticks/s; held key = 1 square per ~150 ms; monster wander step every 0.5-1 s per monster.** DEX/gear don't change exploration speed. Values tunable in JSON config. |
| Q41 | Combat switch | **Freeze, show "Combat!" + initiative order in the stats panel, discard buffered input.** |
| Q42 | Solution | **`DungeonCore` (static lib, no Win32), `Dungeon` (console exe, Win32 render/input/loop), `DungeonTests`.** Core folders: Core, Data, World, Entities, Combat, Items, Magic, Game. |
| Q43 | Tests | **GoogleTest via vcpkg; TDD for rules code (dice, combat, generators), not rendering; seeded RNG for deterministic tests.** |
| Q44 | Compiler | **`/std:c++20 /W4 /permissive- /WX`, x64 only.** |
| Q45 | Milestones | **M1 renderer+input+one generator+walk; M2 all generators+reveal+stairs/depth; M3 entities+wandering+detection; M4 combat+monsters+AI; M5 character creation/classes/races/levelling; M6 items/gear/inventory/loot/merchant; M7 spells+targeting; M8 resting+graveyard+polish.** Phase 2: reactions/opportunity attacks, conditions, subclasses, spell levels 4-9, graph-first generation, features above level 5. |

## Open questions

**None.** The design tree is fully visited. Waiting for the user to confirm we have a shared understanding before any code is written.

## Planned later rounds (not asked yet)

- **Wrap-up.** After round 6, confirm shared understanding with the user. Then (only if they agree) create `GLOSSARY.md` and fill in `CLAUDE.md` before writing any code.
