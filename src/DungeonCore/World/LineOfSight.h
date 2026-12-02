#pragma once

#include "World/Floor.h"
#include "World/Position.h"

namespace dungeon {

// Grid distance where a diagonal step counts as one square (5e grid movement).
int gridDistance(Position a, Position b);

// True if nothing opaque lies strictly between `from` and `to` along the Bresenham line from
// `from`. Walls (and off-floor squares) are opaque; the end squares themselves don't count.
// Game logic only (detection); it is never drawn.
bool hasLineOfSight(const Floor& floor, Position from, Position to);

} // namespace dungeon
