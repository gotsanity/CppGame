#pragma once

#include "Support/FloorChecks.h"
#include "Support/TestGame.h"

#include <cassert>
#include <vector>

namespace dungeon::test {

// The down-stair of the game's current floor (every floor has exactly one).
inline Position downStairOf(const Game& game)
{
    const std::vector<Position> stairs = squaresWithTile(game.snapshot().floor, Tile::DownStair);
    assert(stairs.size() == 1);
    return stairs.front();
}

// Walks the player along a shortest orthogonal path onto the current floor's down-stair.
inline void walkToDownStair(Game& game)
{
    const Snapshot snapshot = game.snapshot();
    walkSteps(game, shortestPathSteps(snapshot.floor, snapshot.playerPosition, downStairOf(game)));
}

// Walks to the down-stair and descends; returns the snapshot of the new floor.
inline Snapshot descendOnce(Game& game)
{
    walkToDownStair(game);
    game.submit(DescendCommand{});
    return game.snapshot();
}

} // namespace dungeon::test
