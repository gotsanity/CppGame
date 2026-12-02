#pragma once

#include "World/FloorSettings.h"

#include <algorithm>

namespace dungeon {

// Timing and tuning values. The defaults are the shipped tuning; the JSON config (ticket 04)
// fills this struct, so every field must keep a sensible default.
struct Settings {
    // Fixed simulation rate: Game::advanceTicks(1) is one tick of this length.
    int ticksPerSecond = 20;
    // A held move steps the player one square this often, independent of DEX or gear.
    int moveIntervalMs = 150;
    // Two WASD keys pressed within this window form a diagonal chord. Read by the executable's
    // input layer only; the facade never sees chords, just 8-way moves.
    int chordWindowMs = 60;

    // Floor generation tuning (size, loop percentage, room limits).
    FloorSettings floor;

    // A duration in whole ticks (rounded to nearest, at least one tick).
    constexpr int ticksFor(int milliseconds) const
    {
        return std::max(1, (milliseconds * ticksPerSecond + 500) / 1000);
    }
};

} // namespace dungeon
