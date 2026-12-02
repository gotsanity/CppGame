#pragma once

#include "Core/Abilities.h"
#include "Entities/RacialTrait.h"

#include <string>

namespace dungeon {

// One playable race from races.json: ability score bonuses, speed and one trait.
struct RaceDefinition {
    std::string id;   // unique key, e.g. "elf"
    std::string name; // shown to the player, e.g. "Elf"
    // Added to the rolled scores (abilities the race doesn't raise are 0).
    AbilityScores abilityBonuses{0, 0, 0, 0, 0, 0};
    int speed = 30; // feet per turn; 5 ft = one square
    bool small = false; // JSON "size": "small" (Halfling); Small creatures fumble heavy weapons
    RacialTrait trait;
};

} // namespace dungeon
