#pragma once

#include "World/FloorSettings.h"

#include <algorithm>

namespace dungeon {

// An inclusive range of milliseconds, e.g. a timer that fires every min..max ms.
struct MillisecondRange {
    int min = 0;
    int max = 0;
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
