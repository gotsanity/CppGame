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
    const D20Roll d20 =
        rollD20Test(random, RollEdge{attacker.advantage, attacker.disadvantage}, attacker.rerollNaturalOnes);
    result.natural = d20.natural;
    result.otherNatural = d20.otherNatural;
    result.advantage = d20.advantage;
    result.rerolledNaturalOne = d20.rerolledNaturalOne;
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
        for (int& die : result.damageRoll.dice) { // Great Weapon Fighting: reroll low dice once
            if (die <= attacker.rerollDamageDiceAtOrBelow) {
                result.rerolledDamageDice.push_back(die);
                const int rerolled = random.uniformInt(1, attacker.damage.sides);
                result.damageRoll.total += rerolled - die;
                die = rerolled;
            }
        }
        result.damage = std::max(0, result.damageRoll.total);
    }
    return result;
}

std::string describeAttack(std::string_view opening, const AttackResult& result)
{
    std::string line = std::string{opening} + ": " + std::to_string(result.natural) + signedTerm(result.attackBonus)
        + " = " + std::to_string(result.total) + " vs AC " + std::to_string(result.targetArmourClass);
    if (result.otherNatural) {
        line += (result.advantage ? ", advantage (" : ", disadvantage (") + std::to_string(*result.otherNatural)
            + " dropped)";
    }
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
