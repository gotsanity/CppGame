#include "Combat/SavingThrow.h"

#include "Core/Dice.h"

namespace dungeon {

SavingThrowResult rollSavingThrow(int modifier, int difficultyClass, RandomSource& random)
{
    SavingThrowResult result;
    result.natural = rollD20(random);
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
    return std::string{opening} + ": " + std::to_string(result.natural) + modifier + " = "
        + std::to_string(result.total) + " vs DC " + std::to_string(result.difficultyClass)
        + (result.success ? ", success." : ", failure.");
}

} // namespace dungeon
