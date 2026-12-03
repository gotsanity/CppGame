#pragma once

#include "Core/Abilities.h"
#include "Core/RandomSource.h"
#include "Data/ClassDefinition.h"
#include "Data/RaceDefinition.h"
#include "Entities/PlayerCharacter.h"

#include <array>

namespace dungeon {

// One ability score rolled 5e-style: 4d6, the lowest die dropped.
struct AbilityRoll {
    std::array<int, 4> dice{}; // as they came up, in order
    int dropped = 0;           // index into `dice` of the lowest (the first one, on a tie)
    int total = 0;             // the other three added up
};

// Rolls four d6 (four uniformInt(1, 6) draws, in order) and drops the lowest.
AbilityRoll rollAbilityScore(RandomSource& random);

// The 5e proficiency bonus for a character level: +2 at 1-4, +3 at 5-8, ... (+1 every 4 levels).
constexpr int proficiencyBonusForLevel(int level)
{
    return 2 + (level - 1) / 4;
}

// Every score plus the race's bonus to it.
AbilityScores applyRacialBonuses(const AbilityScores& rolled, const RaceDefinition& race);

// A level-1 character from rolled scores, a class and a race: racial bonuses applied, HP = hit
// die + CON modifier (at least 1), proficiency +2, the race's speed, size and trait, the class's
// saving throws. It has no gear yet (AC 10 + DEX): Game equips the class's starting gear, which
// is items from items.json.
PlayerCharacter buildCharacter(const AbilityScores& rolled, const ClassDefinition& characterClass,
    const RaceDefinition& race);

} // namespace dungeon
