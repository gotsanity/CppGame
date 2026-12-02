#include "Combat/Hide.h"

#include "Core/Abilities.h"

#include <algorithm>

namespace dungeon {

int passivePerception(const MonsterDefinition& definition)
{
    constexpr int passiveBase = 10;
    return passiveBase + abilityModifier(definition.stats.abilities, Ability::Wisdom);
}

HideAttempt attemptHide(int stealthModifier, std::span<const int> watchersPassivePerception, RandomSource& random)
{
    HideAttempt attempt;
    attempt.modifier = stealthModifier;
    if (watchersPassivePerception.empty()) {
        attempt.hidden = true;
        return attempt;
    }
    attempt.roll = rollD20Test(random);
    attempt.total = attempt.roll->natural + stealthModifier;
    attempt.passivePerception = *std::max_element(watchersPassivePerception.begin(), watchersPassivePerception.end());
    attempt.hidden = attempt.total >= attempt.passivePerception;
    return attempt;
}

} // namespace dungeon
