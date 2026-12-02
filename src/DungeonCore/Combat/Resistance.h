#pragma once

#include "Core/DamageType.h"

#include <optional>
#include <span>

namespace dungeon {

// Damage after resistances (5e): resistance to the damage's type halves it, rounding down.
// Untyped damage is never resisted. `resisted` says whether the halving applied.
struct ResistedDamage {
    int damage = 0;
    bool resisted = false;
};

ResistedDamage applyResistances(int damage, std::optional<DamageType> type, std::span<const DamageType> resistances);

} // namespace dungeon
