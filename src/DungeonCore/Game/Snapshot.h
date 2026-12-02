#pragma once

#include "Game/PlayerStats.h"
#include "World/Floor.h"
#include "World/Position.h"
#include "World/RevealMap.h"

#include <cstdint>

namespace dungeon {

// A read-only copy of everything the executable may draw. Built by Game::snapshot().
// Later tickets add fields (mode, monsters, stats, initiative order, ...) here.
struct Snapshot {
    Floor floor;        // the whole floor; draw only the squares `revealed` marks
    RevealMap revealed; // which squares of `floor` the player has revealed
    Position playerPosition;
    std::uint64_t tick = 0;
    PlayerStats stats;
    bool paused = false;
};

} // namespace dungeon
