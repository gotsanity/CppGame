#pragma once

#include "Data/MonsterDefinition.h"
#include "Entities/PlayerCharacter.h"

namespace dungeon {

// Everything the surprise rule may look at when the player attacks a monster.
struct SurpriseCheck {
    const PlayerCharacter& attacker;
    const MonsterDefinition& target;
    bool targetAware = false; // had the target noticed the player before the attack?
};

// The surprise rule: is the target of the player's attack surprised? A surprised monster loses
// its first turn in the fight. Attacking a monster that hasn't noticed you surprises it.
// Racial and class traits that make surprise easier (Elf Keen Senses) belong here.
bool isSurprised(const SurpriseCheck& check);

} // namespace dungeon
