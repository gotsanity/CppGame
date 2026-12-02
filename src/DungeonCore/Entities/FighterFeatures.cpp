#include "Entities/FighterFeatures.h"

namespace dungeon {

namespace {

constexpr int thirdAttackLevel = 11;
constexpr int fourthAttackLevel = 20;
constexpr int secondActionSurgeLevel = 17;
constexpr int secondWindDie = 10;

} // namespace

int attacksPerAttackAction(const PlayerCharacter& character)
{
    if (!character.hasFeature(fighter_feature::extraAttack)) {
        return 1;
    }
    if (character.level >= fourthAttackLevel) {
        return 4;
    }
    return character.level >= thirdAttackLevel ? 3 : 2;
}

void grantFighterResources(PlayerCharacter& character)
{
    if (character.hasFeature(fighter_feature::secondWind)) {
        character.resources.grant(fighter_feature::secondWind, "Second Wind", 1, Recharge::ShortRest);
    }
    if (character.hasFeature(fighter_feature::actionSurge)) {
        const int uses = character.level >= secondActionSurgeLevel ? 2 : 1;
        character.resources.grant(fighter_feature::actionSurge, "Action Surge", uses, Recharge::ShortRest);
    }
}

DiceExpression secondWindHealing(const PlayerCharacter& character)
{
    return DiceExpression{1, secondWindDie, character.level};
}

} // namespace dungeon
