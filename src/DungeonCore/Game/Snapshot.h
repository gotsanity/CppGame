#pragma once

#include "Game/GameMode.h"
#include "Game/PlayerStats.h"
#include "World/Floor.h"
#include "World/Position.h"
#include "World/RevealMap.h"

#include <cstdint>
#include <string>
#include <vector>

namespace dungeon {

// What the executable may know about one monster on the current floor.
struct MonsterView {
    int id = 0;           // stable while the monster lives (use it to name targets)
    std::string name;
    char glyph = '?';
    Position position;
    int hitPoints = 0;
    bool aware = false;   // has it noticed the player? (unaware monsters can be surprised)
};

// A read-only copy of everything the executable may draw. Built by Game::snapshot().
// Later tickets add fields (initiative order, target, ...) here.
struct Snapshot {
    Floor floor;        // the whole floor; draw only the squares `revealed` marks
    RevealMap revealed; // which squares of `floor` the player has revealed
    Position playerPosition;
    std::uint64_t tick = 0;
    PlayerStats stats;
    bool paused = false;
    GameMode mode = GameMode::Exploration;
    // The monsters on revealed squares of the current floor (hidden ones are left out).
    std::vector<MonsterView> monsters;
};

} // namespace dungeon
