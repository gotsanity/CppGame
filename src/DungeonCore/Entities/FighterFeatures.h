#pragma once

#include "Entities/PlayerCharacter.h"

#include <string_view>

namespace dungeon {

// Fighter class features (5e) that scale with level; PlayerCharacter::hasFeature(id) says
// whether the character has them at all. Fighting Style is in Entities/FightingStyle.h.
namespace fighter_feature {
inline constexpr std::string_view extraAttack = "extra_attack";
inline constexpr std::string_view secondWind = "second_wind";
inline constexpr std::string_view actionSurge = "action_surge";
} // namespace fighter_feature

// How many attacks the Attack action makes: 1, or with Extra Attack 2 (3 from level 11, 4 from
// level 20).
int attacksPerAttackAction(const PlayerCharacter& character);

} // namespace dungeon
