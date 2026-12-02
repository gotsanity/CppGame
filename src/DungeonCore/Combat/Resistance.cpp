#include "Combat/Resistance.h"

#include <algorithm>

namespace dungeon {

ResistedDamage applyResistances(int damage, std::optional<DamageType> type, std::span<const DamageType> resistances)
{
    if (!type || std::ranges::find(resistances, *type) == resistances.end()) {
        return ResistedDamage{damage, false};
    }
    return ResistedDamage{damage / 2, true};
}

} // namespace dungeon
