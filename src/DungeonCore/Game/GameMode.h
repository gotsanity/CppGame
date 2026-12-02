#pragma once

namespace dungeon {

// The game's top-level mode. Exploration runs in real time (ticks move the player and the
// monsters); Combat is turn-based and freezes the real-time simulation. Dead is the end of the
// run (permadeath): every command is ignored and time stands still. Later tickets add character
// creation and the merchant.
enum class GameMode {
    Exploration,
    Combat,
    Dead,
    // Trading with the merchant (Snapshot::shop): buy and sell, real time stands still.
    Merchant,
};

} // namespace dungeon
