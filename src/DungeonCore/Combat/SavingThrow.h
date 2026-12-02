#pragma once

#include "Core/RandomSource.h"

#include <string>
#include <string_view>

namespace dungeon {

// A 5e saving throw: d20 + the save modifier against a difficulty class; meeting the DC
// succeeds. (Unlike attacks, natural 1s and 20s are not automatic.) For effects that call for a
// save, e.g. area spells; nothing in the game makes one yet.
struct SavingThrowResult {
    int natural = 0;
    int modifier = 0;
    int total = 0;
    int difficultyClass = 0;
    bool success = false;
};

SavingThrowResult rollSavingThrow(int modifier, int difficultyClass, RandomSource& random);

// The log line, e.g. "The goblin makes a DEX save: 9 + 2 = 11 vs DC 13, failure."
// `opening` is the clause before the colon.
std::string describeSavingThrow(std::string_view opening, const SavingThrowResult& result);

} // namespace dungeon
