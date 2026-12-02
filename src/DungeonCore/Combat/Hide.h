#pragma once

#include "Core/D20Roll.h"
#include "Core/RandomSource.h"
#include "Data/MonsterDefinition.h"

#include <optional>
#include <span>

namespace dungeon {

// A monster's passive Perception (5e): 10 + its WIS modifier. Monsters have no skill
// proficiencies in this game.
int passivePerception(const MonsterDefinition& definition);

// How a Hide attempt (the Rogue's Cunning Action) went.
struct HideAttempt {
    bool hidden = false;
    // The Stealth check, when some enemy could see the player; nullopt when none could (then
    // hiding needs no roll and always works).
    std::optional<D20Roll> roll;
    int modifier = 0;          // the Stealth modifier
    int total = 0;             // roll + modifier
    int passivePerception = 0; // the best among the enemies that could see the player
};

// Hiding, adapted from 5e: out of every enemy's sight it just works; otherwise it is a Stealth
// check (d20 + `stealthModifier`) against the highest passive Perception among
// `watchersPassivePerception` (the enemies with line of sight); meeting it hides you.
HideAttempt attemptHide(int stealthModifier, std::span<const int> watchersPassivePerception, RandomSource& random);

} // namespace dungeon
