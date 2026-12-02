#pragma once

#include "Core/SeededRandom.h"
#include "Data/ContentLoader.h"
#include "Game/Game.h"
#include "Support/TestData.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dungeon::test {

// Builds a Game the way every facade test should: from a fixed seed through the injected random source.
inline Game makeGame(std::uint64_t seed = 42, Settings settings = {})
{
    return Game{std::make_unique<SeededRandom>(seed), settings};
}

// Builds a seeded Game from inline data files ({"config.json", "{...}"}, ...).
// Throws ContentError if the data is invalid, just as the real game would at startup.
inline Game makeGameFromContent(const ContentFiles& files, std::uint64_t seed = 42)
{
    return Game{std::make_unique<SeededRandom>(seed), loadContent(files)};
}

// Builds a seeded Game whose config.json is `configJson`.
inline Game makeGameFromConfigJson(std::string configJson, std::uint64_t seed = 42)
{
    return makeGameFromContent(ContentFiles{{"config.json", std::move(configJson)}}, seed);
}

// Builds a seeded Game from a fixture directory (tests/DungeonTests/Fixtures/<name>/).
inline Game makeGameFromFixture(std::string_view name, std::uint64_t seed = 42)
{
    return Game{std::make_unique<SeededRandom>(seed), loadContentDirectory(fixtureDirectory(name))};
}

// Builds a seeded Game whose character is made from `choice` (scores as rolled, class id, race id)
// using the classes and races of fixture `fixture`, skipping character creation.
inline Game makeGameWithCharacter(const CharacterChoice& choice, std::string_view fixture = "characters",
    std::uint64_t seed = 42)
{
    return Game{std::make_unique<SeededRandom>(seed), loadContentDirectory(fixtureDirectory(fixture)), choice};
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
