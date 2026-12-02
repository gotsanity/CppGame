#pragma once

#include "Game/PlayerStats.h"
#include "World/Floor.h"
#include "World/Position.h"

#include <cstdint>

namespace dungeon {

// A read-only copy of everything the executable may draw. Built by Game::snapshot().
// Later tickets add fields (mode, monsters, stats, initiative order, ...) here.
struct Snapshot {
    Floor floor;
    Position playerPosition;
    std::uint64_t tick = 0;
    PlayerStats stats;
    bool paused = false;
};

} // namespace dungeon
