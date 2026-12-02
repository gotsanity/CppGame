#include "Combat/SavingThrow.h"

namespace dungeon {

SavingThrowResult rollSavingThrow(int modifier, int difficultyClass, RandomSource& random, RollEdge edge,
    bool rerollNaturalOnes)
{
    const D20Roll d20 = rollD20Test(random, edge, rerollNaturalOnes);
    SavingThrowResult result;
    result.natural = d20.natural;
    result.otherNatural = d20.otherNatural;
    result.advantage = d20.advantage;
    result.rerolledNaturalOne = d20.rerolledNaturalOne;
    result.modifier = modifier;
    result.total = result.natural + modifier;
    result.difficultyClass = difficultyClass;
    result.success = result.total >= difficultyClass;
    return result;
}

std::string describeSavingThrow(std::string_view opening, const SavingThrowResult& result)
{
    const std::string modifier = result.modifier < 0 ? " - " + std::to_string(-result.modifier)
                                                     : " + " + std::to_string(result.modifier);
    std::string line = std::string{opening} + ": " + std::to_string(result.natural) + modifier + " = "
        + std::to_string(result.total) + " vs DC " + std::to_string(result.difficultyClass);
    if (result.otherNatural) {
        line += (result.advantage ? ", advantage (" : ", disadvantage (") + std::to_string(*result.otherNatural)
            + " dropped)";
    }
    return line + (result.success ? ", success." : ", failure.");
}

} // namespace dungeon
