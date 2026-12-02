#pragma once

#include "Combat/PlayerGear.h"

#include <variant>

namespace dungeon {

// What happens to the target when targeting is confirmed. One struct per kind of action; each
// gets a matching private Game::resolveTargetAction(const X&, Monster&) overload (GameTargeting.cpp).
// Spells add their own struct here.

// A weapon attack with the weapon in `hand` (Game::playerAttack; exploring, it starts combat).
struct WeaponAttackAction {
    Hand hand = Hand::Main;
};

using TargetAction = std::variant<WeaponAttackAction>;

} // namespace dungeon
