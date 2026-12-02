#pragma once

#include "Core/SeededRandom.h"
#include "Game/Game.h"

#include <cstdint>
#include <memory>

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

} // namespace dungeon::test
