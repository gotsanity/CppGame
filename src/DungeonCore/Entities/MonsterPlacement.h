#pragma once

#include "Core/RandomSource.h"
#include "Data/MonsterDefinition.h"
#include "Game/Settings.h"
#include "World/Floor.h"
#include "World/Position.h"

#include <cstddef>
#include <vector>

namespace dungeon {

// Picks up to `count` distinct squares for monsters on a freshly generated floor. Works for any
// generator: candidates are the plain Floor squares (never the stair) at least `safeDistance`
// squares (gridDistance) from `start`, outside the start's region when there are enough such
// squares, so no monster begins right on top of the player. Fewer squares come back if the
// floor has fewer candidates.
std::vector<Position> chooseMonsterSquares(
    const Floor& floor, Position start, int count, int safeDistance, RandomSource& random);

// The highest CR that spawns at `depth`: depth / depthsPerChallengeRating (2 in the spec), but
// never below 1/8.
ChallengeRating maxSpawnChallengeRating(int depth, const MonsterScalingSettings& scaling);

// Indices into `definitions` of the monsters that may spawn on a floor at `depth` (CR at most
// maxSpawnChallengeRating), in file order. Empty if none is low enough.
std::vector<std::size_t> spawnableMonsters(
    const std::vector<MonsterDefinition>& definitions, int depth, const MonsterScalingSettings& scaling);

} // namespace dungeon
