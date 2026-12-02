#include "Core/D20Roll.h"

#include "Core/Dice.h"

#include <algorithm>

namespace dungeon {

namespace {

int rollOne(RandomSource& random, bool rerollNaturalOnes, bool& rerolled)
{
    int natural = rollD20(random);
    if (natural == 1 && rerollNaturalOnes) {
        rerolled = true;
        natural = rollD20(random);
    }
    return natural;
}

} // namespace

D20Roll rollD20Test(RandomSource& random, RollEdge edge, bool rerollNaturalOnes)
{
    D20Roll result;
    result.natural = rollOne(random, rerollNaturalOnes, result.rerolledNaturalOne);
    if (edge.hasAdvantage() || edge.hasDisadvantage()) {
        const int second = rollOne(random, rerollNaturalOnes, result.rerolledNaturalOne);
        const int high = std::max(result.natural, second);
        const int low = std::min(result.natural, second);
        result.advantage = edge.hasAdvantage();
        result.natural = result.advantage ? high : low;
        result.otherNatural = result.advantage ? low : high;
    }
    return result;
}

} // namespace dungeon
