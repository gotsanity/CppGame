#include "Entities/Rest.h"

#include <algorithm>
#include <cassert>

namespace dungeon {

HitDieSpend spendHitDie(PlayerCharacter& character, RandomSource& random)
{
    assert(character.hitDiceAvailable() > 0);
    ++character.hitDiceSpent;
    const int constitution = abilityModifier(character.abilities, Ability::Constitution);
    HitDieSpend spend;
    spend.roll = roll(DiceExpression{1, character.hitDie, constitution}, random);
    spend.healing = std::max(0, spend.roll.total);
    const int before = character.hitPoints;
    character.hitPoints = std::min(character.maxHitPoints, character.hitPoints + spend.healing);
    spend.healed = character.hitPoints - before;
    return spend;
}

std::string describe(const HitDieSpend& spend, int hitDie)
{
    return "Hit die (d" + std::to_string(hitDie) + "): " + describe(spend.roll) + " = "
        + std::to_string(spend.healing) + " HP.";
}

void finishShortRest(PlayerCharacter& character)
{
    character.resources.recharge(Recharge::ShortRest);
}

LongRestGains longRest(PlayerCharacter& character)
{
    LongRestGains gains;
    gains.hitPoints = character.maxHitPoints - character.hitPoints;
    character.hitPoints = character.maxHitPoints;
    const int recoverable = std::max(1, character.level / 2);
    const int before = character.hitDiceSpent;
    character.hitDiceSpent = std::max(0, character.hitDiceSpent - recoverable);
    gains.hitDice = before - character.hitDiceSpent;
    character.resources.recharge(Recharge::LongRest);
    return gains;
}

std::string describe(const LongRestGains& gains)
{
    return "You take a long rest: +" + std::to_string(gains.hitPoints) + " HP, " + std::to_string(gains.hitDice)
        + (gains.hitDice == 1 ? " hit die" : " hit dice") + " recovered, abilities recharged.";
}

} // namespace dungeon
