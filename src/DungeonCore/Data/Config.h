#pragma once

namespace dungeon {

// An inclusive range of milliseconds, e.g. a timer that fires every min..max ms.
struct MillisecondRange {
    int min = 0;
    int max = 0;
};

// Tuning values, loaded from config.json. The defaults match the shipped data/config.json,
// so a Game built without content (most tests) behaves like the real game.
struct Config {
    int tickRate = 20;              // simulation ticks per second
    int movementIntervalMs = 150;   // one square per interval while a move key is held
    int chordWindowMs = 60;         // two WASD keys pressed within this window form a diagonal
    MillisecondRange monsterWanderIntervalMs{500, 1000}; // each monster's wander-step timer
};

} // namespace dungeon
