#pragma once

#include "World/FloorSettings.h"

#include <algorithm>

namespace dungeon {

// An inclusive range of milliseconds, e.g. a timer that fires every min..max ms.
struct MillisecondRange {
    int min = 0;
    int max = 0;
};

// How monsters fight (config.json "monsterAi"; Combat/MonsterAi.h).
struct MonsterAiSettings {
    // Skirmishers and casters back away until the player is at least this many squares off.
    int keepDistance = 4;
    // A cowardly monster flees once its HP is below this percentage of its maximum.
    int fleeBelowPercent = 25;
};

// How depth makes monsters harder (config.json "monsterScaling").
struct MonsterScalingSettings {
    // A floor at depth d spawns monsters with CR <= d / depthsPerChallengeRating (at least 1/8).
    int depthsPerChallengeRating = 2;
    // Every `boostEveryFloors` floors below the first, monsters get one more boost of these.
    int boostEveryFloors = 3;
    int hitPointsPerBoost = 5;
    int toHitPerBoost = 1;
    int armourClassPerBoost = 1;

    // How many boosts a monster on a floor at `depth` gets: 0 on depths 1..N, 1 on N+1..2N, ...
    constexpr int boostsAt(int depth) const { return std::max(0, depth - 1) / boostEveryFloors; }
};

// How a new level's hit points are found (config.json "levelling.hitPoints").
enum class HitPointGain {
    Average, // the fixed 5e average: hit die / 2 + 1, plus the CON modifier (the default)
    Roll,    // roll the hit die, plus the CON modifier
};

// Levelling tuning (config.json "levelling"). The 5e tables themselves are in levelling.json
// (Data/LevellingTable.h); these are the choices and the rewards past the table's last level.
struct LevellingSettings {
    HitPointGain hitPoints = HitPointGain::Average;
    // No ability score improvement raises a score above this (5e: 20).
    int abilityScoreMaximum = 20;
    // Levels past the table (past 20): uncapped, with smaller fixed rewards.
    struct PastTable {
        int experiencePerLevel = 50000; // each level past the table costs this much more XP
        int hitPointsPerLevel = 5;      // a flat HP gain (no hit die, no CON modifier)
        // Every this many levels past the table, +1 to an ability of the player's choice.
        int abilityIncreaseEveryLevels = 2;
        // Casters: every this many levels past the table, one more spell slot (1st, 2nd, ... 9th
        // level, then round again). Never spells above 9th level. 0: no more slots.
        int extraSpellSlotEveryLevels = 2;
    } pastTable;
};

// Timing and tuning values. The defaults are the shipped tuning; data/config.json fills this
// struct (Data/ContentLoader.cpp), so every field must keep a sensible default.
struct Settings {
    // Fixed simulation rate: Game::advanceTicks(1) is one tick of this length.
    int ticksPerSecond = 20;
    // A held move steps the player one square this often, independent of DEX or gear.
    int moveIntervalMs = 150;
    // Two WASD keys pressed within this window form a diagonal chord. Read by the executable's
    // input layer only; the facade never sees chords, just 8-way moves.
    int chordWindowMs = 60;
    // Each monster takes a wander step on its own timer, re-rolled in this range.
    MillisecondRange monsterWanderIntervalMs{500, 1000};
    // How many monsters are placed on each new floor (fewer if the floor has too little room).
    int monstersPerFloor = 8;
    // Outside rooms (corridors, caves) the player reveals every square within this many squares
    // (Euclidean). A character may override it (Elf Keen Senses: 5); see Game::setPlayerRevealRadius.
    int revealRadius = 3;

    // Monster behaviour and depth scaling.
    MonsterAiSettings monsterAi;
    MonsterScalingSettings monsterScaling;

    // XP and level-up tuning.
    LevellingSettings levelling;

    // Floor generation tuning (size, loop percentage, room limits).
    FloorSettings floor;

    // The merchant (config.json "merchant"): which floors have one, and what it pays.
    struct Merchant {
        int everyFloors = 5;     // a merchant on every floor whose depth is a multiple of this
        double sellRatio = 0.5;  // selling pays value x this (above 0, below 1: below the buy price)
    } merchant;

    // A duration in whole ticks (rounded to nearest, at least one tick).
    constexpr int ticksFor(int milliseconds) const
    {
        return std::max(1, (milliseconds * ticksPerSecond + 500) / 1000);
    }
};

} // namespace dungeon
