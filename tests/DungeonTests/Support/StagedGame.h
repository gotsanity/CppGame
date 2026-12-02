#pragma once

// Staging a hand-drawn floor with monsters on it, for facade tests that need exact geometry
// ("a monster behind a wall" vs "a monster in line of sight").

#include "Core/SeededRandom.h"
#include "Data/ContentLoader.h"
#include "Game/Game.h"
#include "World/FloorGenerator.h"

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace dungeon::test {

// A FloorGenerator that always returns the same hand-drawn floor, whatever the seed or depth.
//   '#' wall, '.' floor, '@' player start (floor), '>' down-stair.
// Any other character is a floor square (tests use letters to mark monster spots).
// The whole map is one corridor (no regions) unless a test adds some.
class StagedFloorGenerator : public FloorGenerator {
public:
    explicit StagedFloorGenerator(std::vector<std::string> rows)
        : rows_{std::move(rows)}
    {
    }

    GeneratedFloor generate(std::uint64_t, int, const FloorSettings&) const override
    {
        const int height = static_cast<int>(rows_.size());
        const int width = static_cast<int>(rows_.at(0).size());
        GeneratedFloor result{Floor{width, height}, {}, {}};
        bool hasStart = false;
        bool hasStair = false;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const char square = rows_[static_cast<std::size_t>(y)].at(static_cast<std::size_t>(x));
                const Position position{x, y};
                if (square == '#') {
                    continue;
                }
                result.floor.setTile(position, square == '>' ? Tile::DownStair : Tile::Floor);
                if (square == '@') {
                    result.start = position;
                    hasStart = true;
                }
                if (square == '>') {
                    result.downStair = position;
                    hasStair = true;
                }
            }
        }
        if (!hasStart || !hasStair) {
            throw std::invalid_argument{"a staged floor needs one '@' and one '>'"};
        }
        return result;
    }

    // Where `marker` appears on the map (the first occurrence).
    Position find(char marker) const
    {
        for (std::size_t y = 0; y < rows_.size(); ++y) {
            const auto x = rows_[y].find(marker);
            if (x != std::string::npos) {
                return {static_cast<int>(x), static_cast<int>(y)};
            }
        }
        throw std::invalid_argument{std::string{"marker not on the staged map: "} + marker};
    }

private:
    std::vector<std::string> rows_;
};

// Timing used by staged games: 20 ticks per second, a 150 ms move (3 ticks), and no random
// monsters (monstersPerFloor 0) so only the monsters a test places are on the floor.
inline const std::string stagedConfigJson = R"({
    "ticksPerSecond": 20,
    "moveIntervalMs": 150,
    "chordWindowMs": 60,
    "monsterWanderIntervalMs": { "min": 500, "max": 1000 },
    "monstersPerFloor": 0
})";

// A monster definition for monsters.json with the given id, glyph, detection radius and
// wander interval (min == max, so its timing is exact).
inline std::string stagedMonsterJson(const std::string& id, char glyph, int detectionRadius, int wanderMs)
{
    const std::string interval = std::to_string(wanderMs);
    return R"({ "id": ")" + id + R"(", "name": ")" + id + R"(", "glyph": ")" + std::string(1, glyph) + R"(",
        "stats": { "hitPoints": 7, "armourClass": 12, "speed": 30,
                   "abilities": { "str": 10, "dex": 10, "con": 10, "int": 10, "wis": 10, "cha": 10 } },
        "detectionRadius": )" + std::to_string(detectionRadius) + R"(,
        "wanderIntervalMs": { "min": )" + interval + R"(, "max": )" + interval + R"( } })";
}

// A monster that never wanders during a test (a one-hour timer): a sentry.
inline std::string sentryJson(const std::string& id, char glyph, int detectionRadius)
{
    return stagedMonsterJson(id, glyph, detectionRadius, 3'600'000);
}

// Builds a seeded Game on the staged map, with `monsterDefinitions` (comma-separated JSON
// objects) as monsters.json. Every map character that is some definition's glyph gets that
// monster placed on it through Game::placeMonster.
inline Game makeStagedGame(const std::vector<std::string>& rows, const std::string& monsterDefinitions,
    std::uint64_t seed = 42)
{
    ContentSet content = loadContent(ContentFiles{
        {"config.json", stagedConfigJson},
        {"monsters.json", R"({ "monsters": [ )" + monsterDefinitions + " ] }"},
    });
    std::vector<std::pair<std::string, char>> glyphs;
    for (const MonsterDefinition& definition : content.monsters) {
        glyphs.emplace_back(definition.id, definition.glyph);
    }

    Game game{std::make_unique<SeededRandom>(seed), std::move(content), std::make_unique<StagedFloorGenerator>(rows)};
    for (std::size_t y = 0; y < rows.size(); ++y) {
        for (std::size_t x = 0; x < rows[y].size(); ++x) {
            for (const auto& [id, glyph] : glyphs) {
                if (rows[y][x] == glyph) {
                    game.placeMonster(id, {static_cast<int>(x), static_cast<int>(y)});
                }
            }
        }
    }
    return game;
}

} // namespace dungeon::test
