#pragma once

#include "Data/MonsterDefinition.h"
#include "Entities/PlayerCharacter.h"

namespace dungeon {

// Everything the surprise rule may look at when the player attacks a monster.
struct SurpriseCheck {
    const PlayerCharacter& attacker;
    const MonsterDefinition& target;
    bool targetAware = false; // had the target noticed the player before the attack?
    bool targetHasActed = true; // has the target already had a turn in this fight?
};

// The surprise rule: is the target of the player's attack surprised? A surprised monster loses
// its first turn in the fight. Attacking a monster that hasn't noticed you surprises it. A
// character whose racial trait has surprisesUnreadyFoes (Elf Keen Senses) also surprises a
// monster that has noticed it but hasn't yet had a turn in the fight.
bool isSurprised(const SurpriseCheck& check);

} // namespace dungeon
