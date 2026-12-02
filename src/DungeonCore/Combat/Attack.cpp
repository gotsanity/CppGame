#include "Combat/Attack.h"

#include "Core/Abilities.h"

#include <algorithm>

namespace dungeon {

namespace {

constexpr int naturalMiss = 1;
constexpr int naturalCritical = 20;

std::string signedTerm(int value)
{
    return value < 0 ? " - " + std::to_string(-value) : " + " + std::to_string(value);
}

} // namespace

AttackProfile weaponAttack(const PlayerCharacter& character)
{
    const int modifier = abilityModifier(character.abilities, character.weapon.ability);
    DiceExpression damage = character.weapon.damage;
    damage.modifier += modifier;
    return AttackProfile{modifier + character.proficiencyBonus, damage};
}

AttackProfile monsterAttack(const MonsterDefinition& definition)
{
    return attackProfile(definition.attack);
}

AttackProfile attackProfile(const MonsterAttack& attack)
{
    return AttackProfile{attack.toHit, attack.damage};
}

AttackResult resolveAttack(const AttackProfile& attacker, int targetArmourClass, RandomSource& random)
{
    AttackResult result;
    result.natural = rollD20(random);
    if (result.natural == naturalMiss && attacker.rerollNaturalOnes) {
        result.rerolledNaturalOne = true;
        result.natural = rollD20(random);
    }
    result.attackBonus = attacker.attackBonus;
    result.total = result.natural + attacker.attackBonus;
    result.targetArmourClass = targetArmourClass;
    result.critical = result.natural == naturalCritical;
    result.hit = result.natural != naturalMiss && (result.critical || result.total >= targetArmourClass);
    if (result.hit) {
        result.damageDice = attacker.damage;
        if (result.critical) {
            result.damageDice.count *= 2;
        }
        result.damageRoll = roll(attacker.damage, random, result.critical);
        result.damage = std::max(0, result.damageRoll.total);
    }
    return result;
}

std::string describeAttack(std::string_view opening, const AttackResult& result)
{
    std::string line = std::string{opening} + ": " + std::to_string(result.natural) + signedTerm(result.attackBonus)
        + " = " + std::to_string(result.total) + " vs AC " + std::to_string(result.targetArmourClass);
    if (result.natural == naturalMiss) {
        line += ", natural 1";
    }
    if (result.critical) {
        line += ", natural 20";
    }
    if (!result.hit) {
        return line + ", miss.";
    }
    line += result.critical ? ", critical hit for " : ", hit for ";
    return line + std::to_string(result.damage) + " (" + toString(result.damageDice) + ": "
        + describe(result.damageRoll) + ").";
}

} // namespace dungeon
