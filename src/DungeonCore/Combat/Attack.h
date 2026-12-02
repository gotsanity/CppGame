#pragma once

#include "Core/D20Roll.h"
#include "Core/Dice.h"
#include "Core/RandomSource.h"
#include "Data/MonsterDefinition.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dungeon {

// Everything an attack roll needs from the attacker: its to-hit bonus and its damage dice
// (with the damage modifier folded into the expression).
struct AttackProfile {
    int attackBonus = 0;
    DiceExpression damage;
    bool disadvantage = false; // roll two d20s and use the lower
    bool advantage = false;    // roll two d20s and use the higher (cancels out with disadvantage)
    // Halfling Lucky: a natural 1 is rerolled once and the new roll used.
    bool rerollNaturalOnes = false;
    // Great Weapon Fighting: a damage die that comes up this or lower is rerolled once and the
    // new roll used (0: never).
    int rerollDamageDiceAtOrBelow = 0;
};

// The player's attacks (weapon, ability, properties) are worked out in Combat/PlayerGear.h.
// A monster's attack, straight from its stat block.
AttackProfile monsterAttack(const MonsterDefinition& definition);
// Any one monster attack (melee, ranged or spell), straight from its stat block.
AttackProfile attackProfile(const MonsterAttack& attack);

// How one attack roll went (5e): a natural 20 always hits and is critical (damage dice doubled),
// a natural 1 always misses, otherwise d20 + bonus >= AC hits. Damage is only rolled on a hit,
// and is never below 0.
struct AttackResult {
    bool rerolledNaturalOne = false; // a d20 was a 1 and was rerolled (Lucky)
    int natural = 0; // the d20 that counts (the higher with advantage, the lower with disadvantage)
    std::optional<int> otherNatural; // with advantage or disadvantage: the d20 that didn't count
    bool advantage = false;          // otherNatural was dropped for advantage (else disadvantage)
    int attackBonus = 0;
    int total = 0;
    int targetArmourClass = 0;
    bool hit = false;
    bool critical = false;
    DiceExpression damageDice; // as rolled (doubled dice on a critical)
    DiceRoll damageRoll;       // empty when the attack missed (rerolled dice show their new value)
    std::vector<int> rerolledDamageDice; // the damage dice rerolled (Great Weapon Fighting), as first rolled
    int damage = 0;
};

AttackResult resolveAttack(const AttackProfile& attacker, int targetArmourClass, RandomSource& random);

// The log line for an attack, e.g.
//   "You attack the goblin: 12 + 5 = 17 vs AC 15, hit for 7 (1d8+3: 4 + 3)."
//   "The goblin attacks you: 1 + 4 = 5 vs AC 16, natural 1, miss."
// `opening` is the clause before the colon ("You attack the goblin").
std::string describeAttack(std::string_view opening, const AttackResult& result);

} // namespace dungeon
