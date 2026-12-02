#pragma once

#include "Core/D20Roll.h"
#include "Core/RandomSource.h"

#include <optional>
#include <string>
#include <string_view>

namespace dungeon {

// A 5e saving throw: d20 + the save modifier against a difficulty class; meeting the DC
// succeeds. (Unlike attacks, natural 1s and 20s are not automatic.) Spells (Game/GameSpells.cpp)
// and Turn Undead call for them.
struct SavingThrowResult {
    int natural = 0;
    std::optional<int> otherNatural; // with advantage or disadvantage: the d20 that didn't count
    bool advantage = false;          // otherNatural was dropped for advantage (else disadvantage)
    bool rerolledNaturalOne = false; // Halfling Lucky rerolled a 1
    int modifier = 0;
    int total = 0;
    int difficultyClass = 0;
    bool success = false;
};

// The d20 comes from Core/D20Roll.h rollD20Test, so advantage, disadvantage and Lucky apply.
SavingThrowResult rollSavingThrow(int modifier, int difficultyClass, RandomSource& random, RollEdge edge = {},
    bool rerollNaturalOnes = false);

// The log line, e.g. "The goblin makes a DEX save: 9 + 2 = 11 vs DC 13, failure."
// `opening` is the clause before the colon.
std::string describeSavingThrow(std::string_view opening, const SavingThrowResult& result);

} // namespace dungeon
