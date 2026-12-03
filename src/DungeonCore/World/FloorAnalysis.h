#pragma once

#include "World/Floor.h"
#include "World/Position.h"
#include "World/Region.h"

#include <limits>
#include <vector>

namespace dungeon {

// Path-finding facts about a floor that every generator needs to keep its guarantees
// (reachability, stairs placement, loops). Paths use orthogonal steps only.

inline constexpr int unreachableDistance = std::numeric_limits<int>::max();

// Orthogonal-step distance from `start` to every square, row-major (index y * width + x).
// Walls and cut-off squares read unreachableDistance.
std::vector<int> pathDistances(const Floor& floor, Position start);

// The region whose nearest square is farthest from `start` by path distance (ties: lowest id).
// The floor must have at least one region reachable from `start`.
const Region& farthestRegion(const Floor& floor, Position start);

// True if some block of wall is completely encircled by walkable squares, i.e. the walkable
// area contains a loop the player can walk around.
bool hasLoop(const Floor& floor);

} // namespace dungeon
