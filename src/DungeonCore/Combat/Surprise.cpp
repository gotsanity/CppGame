#include "Combat/Surprise.h"

namespace dungeon {

bool isSurprised(const SurpriseCheck& check)
{
    if (!check.targetAware) {
        return true;
    }
    // Keen Senses: a foe that noticed you but hasn't had its first turn yet is still caught out.
    return check.attacker.trait.surprisesUnreadyFoes && !check.targetHasActed;
}

} // namespace dungeon
