#pragma once

#include "Core/Abilities.h"
#include "Core/Dice.h"
#include "Game/Settings.h"

#include <string>

namespace dungeon {

// A monster's attack, as a 5e stat block gives it: "Scimitar: +4 to hit, 1d6+2 slashing".
// The to-hit bonus and the damage modifier already include the ability modifier and proficiency.
struct MonsterAttack {
    std::string name = "Strike";
    int toHit = 0;
    DiceExpression damage{1, 4, 0};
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
    MonsterAttack attack;
    // The monster notices the player within this many squares (counting diagonals as one),
    // and only with a clear line of sight.
    int detectionRadius = 0;
    // Its wander timer is re-rolled in this range after every step. Defaults to the
    // config's monsterWanderIntervalMs when monsters.json leaves it out.
    MillisecondRange wanderIntervalMs{500, 1000};
};

} // namespace dungeon
