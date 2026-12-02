#pragma once

#include "Core/RandomSource.h"
#include "World/Floor.h"
#include "World/Position.h"

#include <vector>

namespace dungeon {

// Picks up to `count` distinct squares for monsters on a freshly generated floor. Works for any
// generator: candidates are the plain Floor squares (never the stair) at least `safeDistance`
// squares (gridDistance) from `start`, outside the start's region when there are enough such
// squares, so no monster begins right on top of the player. Fewer squares come back if the
// floor has fewer candidates.
std::vector<Position> chooseMonsterSquares(
    const Floor& floor, Position start, int count, int safeDistance, RandomSource& random);

} // namespace dungeon
