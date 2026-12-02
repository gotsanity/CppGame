#pragma once

#include "Core/SeededRandom.h"
#include "Data/ContentLoader.h"
#include "Game/Game.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace dungeon::test {

// Builds a Game the way every facade test should: from a fixed seed through the injected random source.
inline Game makeGame(std::uint64_t seed = 42)
{
    return Game{std::make_unique<SeededRandom>(seed)};
}

// Builds a seeded Game from inline data files ({"config.json", "{...}"}, ...).
// Throws ContentError if the data is invalid, just as the real game would at startup.
inline Game makeGameFromContent(const ContentFiles& files, std::uint64_t seed = 42)
{
    return Game{std::make_unique<SeededRandom>(seed), GameOptions{loadContent(files)}};
}

// Builds a seeded Game whose config.json is `configJson`.
inline Game makeGameFromConfigJson(std::string configJson, std::uint64_t seed = 42)
{
    return makeGameFromContent(ContentFiles{{"config.json", std::move(configJson)}}, seed);
}

// Sends the same move `times` times.
inline void moveRepeatedly(Game& game, Direction direction, int times)
{
    for (int i = 0; i < times; ++i) {
        game.submit(MoveCommand{direction});
    }
}

} // namespace dungeon::test
