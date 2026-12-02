#pragma once

#include "Core/Dice.h"
#include "Core/RandomSource.h"
#include "Entities/PlayerCharacter.h"

#include <string>

namespace dungeon {

// The 5e rest rules for the player. Game decides when a rest is allowed (Game/GameRest.cpp);
// these apply it to the character.

// One hit die spent during a short rest.
struct HitDieSpend {
    DiceRoll roll; // d<hitDie> + CON modifier
    int healing = 0; // the roll's total, at least 0, before the cap at max HP
    int healed = 0;  // what was actually regained (capped at max HP)
};

// Spends one of `character`'s hit dice (there must be one left): rolls its class hit die plus
// the CON modifier (at least 0 per die, as in 5e) and heals that much, up to max HP.
HitDieSpend spendHitDie(PlayerCharacter& character, RandomSource& random);

// "Hit die (d10): 6 + 2 = 8 HP."
std::string describe(const HitDieSpend& spend, int hitDie);

// The short rest's other recovery: every short-rest resource is recharged.
void finishShortRest(PlayerCharacter& character);

struct LongRestGains {
    int hitPoints = 0; // HP regained
    int hitDice = 0;   // hit dice regained
};

// A long rest: full HP, every limited-use resource recharged, and spent hit dice regained up to
// half the character's total (its level), at least 1.
LongRestGains longRest(PlayerCharacter& character);

// "You take a long rest: +7 HP, 1 hit die recovered."
std::string describe(const LongRestGains& gains);

} // namespace dungeon
