#pragma once

#include "Entities/PlayerCharacter.h"

#include "Core/Dice.h"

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

// Registers the limited-use resources the character's fighter features give, sized for its level
// (Entities/LimitedResource.h): Second Wind 1 use and Action Surge 1 use (2 from level 17), both
// per short rest. Safe to call again whenever features or level change: re-granting the same
// maximum changes nothing. Called at creation, on level-up and by Game::setPlayerCharacter.
void grantFighterResources(PlayerCharacter& character);

// Second Wind heals 1d10 + fighter level.
DiceExpression secondWindHealing(const PlayerCharacter& character);

} // namespace dungeon
