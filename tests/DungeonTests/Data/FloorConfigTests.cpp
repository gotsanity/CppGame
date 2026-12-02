// The optional "floor" section of config.json: floor generation tuning.

#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::HasSubstr;

const std::string timing = R"(
    "ticksPerSecond": 20,
    "moveIntervalMs": 150,
    "chordWindowMs": 60,
    "monsterWanderIntervalMs": { "min": 500, "max": 1000 })";

std::string configWithFloor(const std::string& floorJson)
{
    return "{" + timing + R"(, "floor": )" + floorJson + "}";
}

const std::string validFloor = R"({
    "width": 120, "height": 50, "loopPercent": 15,
    "rooms": { "minSize": 5, "maxSize": 9, "maxRooms": 20, "placementAttempts": 200 }
})";

TEST(FloorConfig, TheFloorSectionDrivesGenerationTuning)
{
    const Game game = makeGameFromConfigJson(configWithFloor(validFloor));

    const FloorSettings& floor = game.settings().floor;
    EXPECT_EQ(floor.width, 120);
    EXPECT_EQ(floor.height, 50);
    EXPECT_EQ(floor.loopPercent, 15);
    EXPECT_EQ(floor.rooms.minSize, 5);
    EXPECT_EQ(floor.rooms.maxSize, 9);
    EXPECT_EQ(floor.rooms.maxRooms, 20);
    EXPECT_EQ(floor.rooms.placementAttempts, 200);
    EXPECT_EQ(game.snapshot().floor.width(), 120);
    EXPECT_EQ(game.snapshot().floor.height(), 50);
}

TEST(FloorConfig, WithoutAFloorSectionTheDefaultsApply)
{
    const Game game = makeGameFromConfigJson("{" + timing + "}");

    EXPECT_EQ(game.settings().floor, FloorSettings{});
}

TEST(FloorConfig, TheShippedConfigsFloorsAreBiggerThanTheMapView)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());

    EXPECT_GT(content.settings.floor.width, 89);
    EXPECT_GT(content.settings.floor.height, 33);
}

std::string fieldRejected(const std::string& floorJson)
{
    try {
        makeGameFromConfigJson(configWithFloor(floorJson));
    }
    catch (const ContentError& error) {
        return error.field();
    }
    return "(accepted)";
}

TEST(FloorConfig, ALoopPercentOutside0To100IsRejected)
{
    EXPECT_EQ(fieldRejected(R"({ "width": 120, "height": 50, "loopPercent": 101,
        "rooms": { "minSize": 5, "maxSize": 9, "maxRooms": 20, "placementAttempts": 200 } })"),
              "floor.loopPercent");
    EXPECT_EQ(fieldRejected(R"({ "width": 120, "height": 50, "loopPercent": -1,
        "rooms": { "minSize": 5, "maxSize": 9, "maxRooms": 20, "placementAttempts": 200 } })"),
              "floor.loopPercent");
}

TEST(FloorConfig, ARoomMaxSizeBelowMinSizeIsRejected)
{
    EXPECT_EQ(fieldRejected(R"({ "width": 120, "height": 50, "loopPercent": 20,
        "rooms": { "minSize": 9, "maxSize": 5, "maxRooms": 20, "placementAttempts": 200 } })"),
              "floor.rooms.maxSize");
}

TEST(FloorConfig, RoomsTooBigForTheFloorAreRejected)
{
    EXPECT_EQ(fieldRejected(R"({ "width": 30, "height": 12, "loopPercent": 20,
        "rooms": { "minSize": 4, "maxSize": 11, "maxRooms": 20, "placementAttempts": 200 } })"),
              "floor.rooms.maxSize");
}

TEST(FloorConfig, AMissingFloorFieldIsNamedByItsFullPath)
{
    EXPECT_EQ(fieldRejected(R"({ "width": 120, "height": 50,
        "rooms": { "minSize": 5, "maxSize": 9, "maxRooms": 20, "placementAttempts": 200 } })"),
              "floor.loopPercent");
}

std::string floorWithGenerators(const std::string& generatorsJson)
{
    return R"({ "width": 120, "height": 50, "loopPercent": 20,
        "rooms": { "minSize": 5, "maxSize": 9, "maxRooms": 20, "placementAttempts": 200 },
        "generators": )" +
           generatorsJson + "}";
}

TEST(FloorConfig, TheGeneratorsSectionWeightsTheListedGeneratorsAndLeavesOutTheRest)
{
    const Game game = makeGameFromConfigJson(configWithFloor(floorWithGenerators(R"({ "bsp": 3 })")));

    EXPECT_EQ(game.settings().floor.generatorWeights.bsp, 3);
    EXPECT_EQ(game.settings().floor.generatorWeights.roomsAndCorridors, 0);
}

TEST(FloorConfig, WithoutAGeneratorsSectionEveryGeneratorHasItsDefaultWeight)
{
    const Game game = makeGameFromConfigJson(configWithFloor(validFloor));

    EXPECT_EQ(game.settings().floor.generatorWeights, FloorSettings::GeneratorWeights{});
    EXPECT_GT(FloorSettings::GeneratorWeights{}.roomsAndCorridors, 0);
    EXPECT_GT(FloorSettings::GeneratorWeights{}.bsp, 0);
}

TEST(FloorConfig, TheShippedConfigUsesBothRoomGenerators)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());

    EXPECT_GT(content.settings.floor.generatorWeights.roomsAndCorridors, 0);
    EXPECT_GT(content.settings.floor.generatorWeights.bsp, 0);
}

TEST(FloorConfig, AnUnknownGeneratorIsRejected)
{
    EXPECT_EQ(fieldRejected(floorWithGenerators(R"({ "bsp": 1, "mazes": 1 })")), "floor.generators.mazes");
}

TEST(FloorConfig, ANegativeGeneratorWeightIsRejected)
{
    EXPECT_EQ(fieldRejected(floorWithGenerators(R"({ "bsp": -1, "roomsAndCorridors": 1 })")),
              "floor.generators.bsp");
}

TEST(FloorConfig, GeneratorWeightsThatAreAllZeroAreRejected)
{
    EXPECT_EQ(fieldRejected(floorWithGenerators(R"({ "bsp": 0 })")), "floor.generators");
}

} // namespace
} // namespace dungeon::test
