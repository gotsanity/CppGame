#pragma once

#include "Core/RandomSource.h"

#include <optional>

namespace dungeon {

// Whether a d20 test (attack roll, ability check, saving throw) is rolled with advantage (two
// d20s, the higher counts) or disadvantage (two d20s, the lower counts). 5e: any advantage and
// any disadvantage cancel out, leaving one d20.
struct RollEdge {
    bool advantage = false;
    bool disadvantage = false;

    bool hasAdvantage() const { return advantage && !disadvantage; }
    bool hasDisadvantage() const { return disadvantage && !advantage; }
};

// One d20 test's dice.
struct D20Roll {
    int natural = 0;                 // the d20 that counts
    std::optional<int> otherNatural; // with advantage or disadvantage: the d20 that didn't count
    bool advantage = false;          // otherNatural was dropped as the lower (else as the higher)
    bool rerolledNaturalOne = false; // a d20 came up 1 and was rerolled (Halfling Lucky)
};

// Rolls the d20 (uniformInt(1, 20)) and, with net advantage or disadvantage, a second one.
// With `rerollNaturalOnes`, each die that comes up 1 is rerolled once, straight after it.
D20Roll rollD20Test(RandomSource& random, RollEdge edge = {}, bool rerollNaturalOnes = false);

} // namespace dungeon
