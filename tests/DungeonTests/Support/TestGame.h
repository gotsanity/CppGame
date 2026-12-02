#pragma once

#include "Core/SeededRandom.h"
#include "Game/Game.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace dungeon::test {

// Builds a Game the way every facade test should: from a fixed seed through the injected random source.
inline Game makeGame(std::uint64_t seed = 42, Settings settings = {})
{
    return Game{std::make_unique<SeededRandom>(seed), settings};
}

// Sends the same move `times` times.
inline void moveRepeatedly(Game& game, Direction direction, int times)
{
    for (int i = 0; i < times; ++i) {
        game.submit(MoveCommand{direction});
    }
}

// Takes one orthogonal step per offset (each must be one of {0,-1}, {1,0}, {0,1}, {-1,0}),
// releasing the key after each so no held move repeats.
inline void walkSteps(Game& game, const std::vector<Position>& steps)
{
    for (const Position step : steps) {
        const Direction direction = step.y < 0 ? Direction::North
                                    : step.y > 0 ? Direction::South
                                    : step.x > 0 ? Direction::East
                                                 : Direction::West;
        game.submit(MoveCommand{direction});
        game.submit(StopMovingCommand{});
    }
}

} // namespace dungeon::test
