#pragma once

namespace dungeon {

// The game's top-level mode. Exploration runs in real time (ticks move the player and the
// monsters); Combat is turn-based and freezes the real-time simulation. Later tickets add
// character creation, merchant and death.
enum class GameMode {
    Exploration,
    Combat,
};

} // namespace dungeon
