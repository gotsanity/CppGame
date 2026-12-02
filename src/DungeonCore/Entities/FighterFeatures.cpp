#include "Entities/FighterFeatures.h"

namespace dungeon {

namespace {

constexpr int thirdAttackLevel = 11;
constexpr int fourthAttackLevel = 20;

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

} // namespace dungeon
