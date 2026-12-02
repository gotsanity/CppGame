#pragma once

#include "Combat/Attack.h"
#include "Combat/PlayerGear.h"
#include "Core/Dice.h"

namespace dungeon {

// The Rogue's Sneak Attack (5e), adapted: there are no allies, so the "an enemy of the target is
// next to it" route never applies; advantage is the only way in.

// The extra damage at a rogue level: ceil(level / 2) d6 (1d6 at 1, 3d6 at 5, 10d6 at 20, and
// on past 20). A critical hit doubles these dice like the weapon's.
constexpr DiceExpression sneakAttackDice(int level)
{
    return DiceExpression{(level + 1) / 2, 6, 0};
}

// Does this attack earn Sneak Attack damage? It must hit, with a finesse or ranged weapon, and
// with advantage that disadvantage didn't cancel. (The feature and the once-per-turn limit are
// the caller's to check.)
inline bool qualifiesForSneakAttack(const PlayerWeaponAttack& attack, const AttackResult& result)
{
    return result.hit && result.advantage && result.otherNatural.has_value() && (attack.finesse || attack.ranged);
}

} // namespace dungeon
