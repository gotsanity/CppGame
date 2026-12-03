#pragma once

#include "World/Floor.h"
#include "World/Position.h"

#include <functional>
#include <optional>

namespace dungeon {

// The next square for a creature at `from` walking towards `goal` (8-way steps, a diagonal costs
// one square), along a shortest path over walkable squares that `isBlocked` doesn't rule out
// (other creatures). `goal` itself may be occupied: the walker stops next to it.
// Returns nullopt when `from` is already next to `goal` or no step gets it any closer.
std::optional<Position> stepToward(
    const Floor& floor, Position from, Position goal, const std::function<bool(Position)>& isBlocked);

} // namespace dungeon
