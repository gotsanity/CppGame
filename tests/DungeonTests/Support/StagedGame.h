#pragma once

// Staging a hand-drawn floor with monsters on it, for facade tests that need exact geometry
// ("a monster behind a wall" vs "a monster in line of sight").

#include "Core/ScriptedRandom.h"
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
enum class StagedLayout {
    // Every walkable square is one Room, so the player reveals the whole map on arrival.
    OneRoom,
    // No regions: the player reveals only within the reveal radius, like in a corridor.
    Corridor,
    // Squares marked with a digit '1'-'9' are floor, and each digit's squares form one Room;
    // every other walkable square (including '@' and '>') belongs to no region.
    NumberedRooms,
};

class StagedFloorGenerator : public FloorGenerator {
public:
    explicit StagedFloorGenerator(std::vector<std::string> rows, StagedLayout layout = StagedLayout::OneRoom)
        : rows_{std::move(rows)}
        , layout_{layout}
    {
    }

    GeneratedFloor generate(std::uint64_t, int, const FloorSettings&) const override
    {
        const int height = static_cast<int>(rows_.size());
        const int width = static_cast<int>(rows_.at(0).size());
        GeneratedFloor result{Floor{width, height}, {}, {}};
        bool hasStart = false;
        bool hasStair = false;
        std::vector<Position> walkable;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const char square = rows_[static_cast<std::size_t>(y)].at(static_cast<std::size_t>(x));
                const Position position{x, y};
                if (square == '#') {
                    continue;
                }
                result.floor.setTile(position, square == '>' ? Tile::DownStair : Tile::Floor);
                walkable.push_back(position);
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
        if (layout_ == StagedLayout::OneRoom) {
            result.floor.addRegion(RegionKind::Room, std::move(walkable));
        }
        if (layout_ == StagedLayout::NumberedRooms) {
            for (char digit = '1'; digit <= '9'; ++digit) {
                std::vector<Position> tiles;
                for (const Position position : walkable) {
                    if (rows_[static_cast<std::size_t>(position.y)][static_cast<std::size_t>(position.x)] == digit) {
                        tiles.push_back(position);
                    }
                }
                if (!tiles.empty()) {
                    result.floor.addRegion(RegionKind::Room, std::move(tiles));
                }
            }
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
    StagedLayout layout_;
};

// config.json for staged games: 20 ticks per second, a 150 ms move (3 ticks), reveal radius 3,
// and `monstersPerFloor` random monsters per floor (by default none, so only the monsters a
// test places are on the floor). `extraSections` (e.g. R"("monsterAi": {...})") is added as is.
inline std::string stagedConfigJson(int monstersPerFloor = 0, const std::string& extraSections = {})
{
    return R"({
        "ticksPerSecond": 20,
        "moveIntervalMs": 150,
        "chordWindowMs": 60,
        "monsterWanderIntervalMs": { "min": 500, "max": 1000 },
        "revealRadius": 3,
        "monstersPerFloor": )" + std::to_string(monstersPerFloor)
        + (extraSections.empty() ? std::string{} : ", " + extraSections) + "}";
}

// A monster definition for monsters.json, with every field a test might want to pin.
// The defaults are a goblin-ish sentry: 7 HP, AC 12, DEX 10, speed 30, +4 to hit for 1d6+2,
// and a one-hour wander timer (it never wanders during a test).
struct StagedMonster {
    std::string id;
    char glyph = '?';
    int detectionRadius = 6;
    int wanderMs = 3'600'000;
    int hitPoints = 7;
    int armourClass = 12;
    int speed = 30;
    int dexterity = 10;
    int toHit = 4;
    std::string damage = "1d6+2";
    // Optional monsters.json fields (#14); left empty they are omitted, so the loader's defaults
    // apply (a brute, not cowardly, CR 1/8, melee only).
    std::string ai;           // "brute", "skirmisher" or "caster"
    bool cowardly = false;
    std::string cr;           // "1/8", "1/4", "1/2", "1", "2", ...
    std::string rangedAttack; // a JSON object, see rangedJson()
    std::string spell;        // a JSON object, see rangedJson()
    std::string damageType;   // the melee attack's 5e damage type, e.g. "poison"; omitted if empty
    std::string type;         // the creature type, e.g. "undead"; omitted if empty
    int wisdom = 10;

    std::string json() const
    {
        std::string optional;
        if (!ai.empty()) {
            optional += R"(, "ai": ")" + ai + '"';
        }
        if (!type.empty()) {
            optional += R"(, "type": ")" + type + '"';
        }
        if (cowardly) {
            optional += R"(, "cowardly": true)";
        }
        if (!cr.empty()) {
            optional += R"(, "cr": ")" + cr + '"';
        }
        if (!rangedAttack.empty()) {
            optional += R"(, "rangedAttack": )" + rangedAttack;
        }
        if (!spell.empty()) {
            optional += R"(, "spell": )" + spell;
        }
        const std::string attackType = damageType.empty() ? "" : R"(, "damageType": ")" + damageType + '"';
        const std::string interval = std::to_string(wanderMs);
        return R"({ "id": ")" + id + R"(", "name": ")" + id + R"(", "glyph": ")" + std::string(1, glyph) + R"(",
            "stats": { "hitPoints": )" + std::to_string(hitPoints) + R"(, "armourClass": )"
            + std::to_string(armourClass) + R"(, "speed": )" + std::to_string(speed) + R"(,
                "abilities": { "str": 10, "dex": )" + std::to_string(dexterity)
            + R"(, "con": 10, "int": 10, "wis": )" + std::to_string(wisdom) + R"(, "cha": 10 } },
            "attack": { "name": "Claw", "toHit": )" + std::to_string(toHit) + R"(, "damage": ")" + damage + R"(")" + attackType + R"( },
            "detectionRadius": )" + std::to_string(detectionRadius) + R"(,
            "wanderIntervalMs": { "min": )" + interval + R"(, "max": )" + interval + R"( })" + optional + " }";
    }
};

// A ranged attack or spell object for StagedMonster::rangedAttack / spell; range in feet.
inline std::string rangedJson(const std::string& name, int toHit, const std::string& damage, int rangeFeet)
{
    return R"({ "name": ")" + name + R"(", "toHit": )" + std::to_string(toHit) + R"(, "damage": ")" + damage
        + R"(", "range": )" + std::to_string(rangeFeet) + " }";
}

// A monster definition for monsters.json with the given id, glyph, detection radius and
// wander interval (min == max, so its timing is exact).
inline std::string stagedMonsterJson(const std::string& id, char glyph, int detectionRadius, int wanderMs)
{
    StagedMonster monster{id, glyph};
    monster.detectionRadius = detectionRadius;
    monster.wanderMs = wanderMs;
    return monster.json();
}

// A monster that never wanders during a test (a one-hour timer): a sentry.
inline std::string sentryJson(const std::string& id, char glyph, int detectionRadius)
{
    return stagedMonsterJson(id, glyph, detectionRadius, 3'600'000);
}

struct StagedOptions {
    StagedLayout layout = StagedLayout::OneRoom;
    int monstersPerFloor = 0; // random monsters on every floor, besides those drawn on the map
    std::uint64_t seed = 42;
    std::string extraConfig; // extra config.json sections, see stagedConfigJson
    // More data files besides config/monsters (e.g. classes.json and races.json, to give the
    // player a real character with Game::createCharacter; items.json, loot.json).
    ContentFiles extraFiles;
};

// Builds a Game drawing from `random` on the staged map (every floor, at every depth, is this
// map), with `monsterDefinitions` (comma-separated JSON objects) as monsters.json. Every map
// character that is some definition's glyph gets that monster placed on it through
// Game::placeMonster.
inline Game makeStagedGameWith(std::unique_ptr<RandomSource> random, const std::vector<std::string>& rows,
    const std::string& monsterDefinitions, const StagedOptions& options = {})
{
    ContentFiles files{
        {"config.json", stagedConfigJson(options.monstersPerFloor, options.extraConfig)},
        {"monsters.json", R"({ "monsters": [ )" + monsterDefinitions + " ] }"},
    };
    files.insert(options.extraFiles.begin(), options.extraFiles.end());
    ContentSet content = loadContent(files);
    std::vector<std::pair<std::string, char>> glyphs;
    for (const MonsterDefinition& definition : content.monsters) {
        glyphs.emplace_back(definition.id, definition.glyph);
    }

    Game game{std::move(random), std::move(content), std::make_unique<StagedFloorGenerator>(rows, options.layout)};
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

// As makeStagedGameWith, drawing from a SeededRandom with options.seed.
inline Game makeStagedGame(const std::vector<std::string>& rows, const std::string& monsterDefinitions,
    StagedOptions options = {})
{
    return makeStagedGameWith(std::make_unique<SeededRandom>(options.seed), rows, monsterDefinitions, options);
}

// A staged game whose dice the test controls: force rolls through `dice` (the game owns it).
// Draws nobody forced come from a SeededRandom with options.seed.
struct StagedFight {
    Game game;
    ScriptedRandom& dice;
};

inline StagedFight makeStagedFight(const std::vector<std::string>& rows, const std::string& monsterDefinitions,
    StagedOptions options = {})
{
    auto random = std::make_unique<ScriptedRandom>(options.seed);
    ScriptedRandom& dice = *random;
    return StagedFight{makeStagedGameWith(std::move(random), rows, monsterDefinitions, options), dice};
}

} // namespace dungeon::test
