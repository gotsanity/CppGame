#pragma once

#include "Core/DamageType.h"

#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// A race's one trait (races.json). Its mechanical effects are data, so the game never checks a
// trait's id: any race could be given them.
struct RacialTrait {
    std::string id;          // e.g. "keenSenses"
    std::string name;        // e.g. "Keen Senses"
    std::string description; // one line for the creation screen
    // Reveals this far outside rooms instead of Settings::revealRadius (Keen Senses: 5).
    std::optional<int> revealRadius;
    // The character notices monsters this many squares before they notice it. Mechanically:
    // every monster's detection radius against this character is this much smaller (never below
    // 0), so a monster with radius 6 must come within 4 squares to spot a Keen Senses elf.
    int detectionRangeBonus = 0;
    // Easier surprise (Keen Senses): attacking a monster that has noticed the character but
    // hasn't yet had a turn in the fight still surprises it (Combat/Surprise.h).
    bool surprisesUnreadyFoes = false;
    // Lucky (Halfling): a natural 1 on the character's attack roll is rerolled once, and the new
    // roll stands (even another 1).
    bool rerollNaturalOnes = false;
    // Damage types the character resists: damage of these types is halved, rounding down
    // (Dwarven Resilience: poison). Applied by Combat/Resistance.h.
    std::vector<DamageType> resistances;
};

} // namespace dungeon
