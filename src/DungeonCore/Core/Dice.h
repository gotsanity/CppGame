#pragma once

#include "Core/RandomSource.h"

#include <string>
#include <string_view>
#include <vector>

namespace dungeon {

// Dice notation: "NdS+M", e.g. "2d6+3", "1d8", "d20", "1d4-1". The count and modifier are
// optional (count defaults to 1, modifier to 0).
struct DiceExpression {
    int count = 1;
    int sides = 6;
    int modifier = 0;

    friend bool operator==(const DiceExpression&, const DiceExpression&) = default;
};

// Parses dice notation. Throws std::invalid_argument (saying what is wrong) for anything else,
// including zero dice, fewer than two sides, or stray characters.
DiceExpression parseDice(std::string_view notation);

// Back to notation: {2, 6, 3} -> "2d6+3", {1, 8, 0} -> "1d8", {1, 4, -1} -> "1d4-1".
std::string toString(const DiceExpression& dice);

// One roll of a dice expression: every die as it came up, the modifier and the total.
struct DiceRoll {
    std::vector<int> dice;
    int modifier = 0;
    int total = 0;
};

// Rolls `dice` through `random` (each die is one uniformInt(1, sides) draw, in order).
// A critical roll doubles the number of dice but not the modifier (5e critical hits).
DiceRoll roll(const DiceExpression& dice, RandomSource& random, bool critical = false);

// One d20: uniformInt(1, 20).
int rollD20(RandomSource& random);

// The roll written out for the log: "3 + 5 + 2" (each die, then the modifier if any).
std::string describe(const DiceRoll& roll);

} // namespace dungeon
