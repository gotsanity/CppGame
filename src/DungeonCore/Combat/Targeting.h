#pragma once

#include "World/Floor.h"
#include "World/Position.h"
#include "World/RevealMap.h"

#include <span>
#include <string>
#include <vector>

namespace dungeon {

// Targeting is creature-based, never tile-based: an action that needs a target asks for "a
// creature within range R", and the player picks one of the valid targets.

// What an action asks of targeting. Weapon attacks and spells each build one.
struct TargetingRequest {
    std::string actionName; // for the log: "Aiming your Shortbow." / "Aiming Fireball."
    int range = 1;          // squares, by grid distance (a diagonal counts as one)
    // 0: the target alone. 1: the target and every creature in the 8 squares around it (5e area
    // spells), the player included.
    int areaRadius = 0;
};

// A creature that might be targeted.
struct TargetCandidate {
    int id = 0;
    Position position;
};

// The valid targets for `request` from `from`, nearest first (by grid distance; the lower id on a
// tie). Valid: on a revealed square, within range, and, past arm's length (grid distance 1), in
// line of sight.
std::vector<int> validTargets(const TargetingRequest& request, Position from, std::span<const TargetCandidate> candidates,
    const Floor& floor, const RevealMap& revealed);

// The walkable squares an area effect of `radius` centred on `center` covers (the center itself
// and the squares within `radius`, by grid distance), row by row. Empty for radius 0: no area.
std::vector<Position> areaOfEffect(const Floor& floor, Position center, int radius);

} // namespace dungeon
