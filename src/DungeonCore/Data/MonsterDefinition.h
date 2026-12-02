#pragma once

#include "Game/Settings.h"

#include <string>

namespace dungeon {

// The six 5e ability scores.
struct AbilityScores {
    int strength = 10;
    int dexterity = 10;
    int constitution = 10;
    int intelligence = 10;
    int wisdom = 10;
    int charisma = 10;
};

// A monster type's combat numbers (5e stat block, trimmed to what the game uses so far).
struct MonsterStats {
    int hitPoints = 1;
    int armourClass = 10;
    int speed = 30; // feet per turn; 5 ft = one square
    AbilityScores abilities;
};

// One monster type from monsters.json. Placed monsters (Entities/Monster.h) refer to it.
struct MonsterDefinition {
    std::string id;   // unique key, e.g. "goblin"
    std::string name; // shown in the log, e.g. "Goblin"
    char glyph = '?'; // drawn on the map
    MonsterStats stats;
    // The monster notices the player within this many squares (counting diagonals as one),
    // and only with a clear line of sight.
    int detectionRadius = 0;
    // Its wander timer is re-rolled in this range after every step. Defaults to the
    // config's monsterWanderIntervalMs when monsters.json leaves it out.
    MillisecondRange wanderIntervalMs{500, 1000};
};

} // namespace dungeon
