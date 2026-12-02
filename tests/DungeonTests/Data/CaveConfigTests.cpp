// The optional "caves" sub-section of config.json's "floor" section: cave generator tuning.

#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

std::string configWithCaves(const std::string& cavesJson)
{
    return R"({
        "ticksPerSecond": 20, "moveIntervalMs": 150, "chordWindowMs": 60,
        "monsterWanderIntervalMs": { "min": 500, "max": 1000 },
        "floor": {
            "width": 120, "height": 50, "loopPercent": 15,
            "rooms": { "minSize": 5, "maxSize": 9, "maxRooms": 20, "placementAttempts": 200 })" +
           (cavesJson.empty() ? "" : R"(, "caves": )" + cavesJson) + "}}";
}

std::string fieldRejected(const std::string& cavesJson)
{
    try {
        makeGameFromConfigJson(configWithCaves(cavesJson));
    }
    catch (const ContentError& error) {
        return error.field();
    }
    return "(accepted)";
}

TEST(CaveConfig, TheCavesSectionDrivesCaveTuning)
{
    const Game game =
        makeGameFromConfigJson(configWithCaves(R"({ "fillPercent": 40, "smoothingPasses": 3, "regionSize": 15 })"));

    const FloorSettings::Caves& caves = game.settings().floor.caves;
    EXPECT_EQ(caves.fillPercent, 40);
    EXPECT_EQ(caves.smoothingPasses, 3);
    EXPECT_EQ(caves.regionSize, 15);
}

TEST(CaveConfig, WithoutACavesSectionTheCaveDefaultsApply)
{
    const Game game = makeGameFromConfigJson(configWithCaves(""));

    EXPECT_EQ(game.settings().floor.caves, FloorSettings::Caves{});
}

TEST(CaveConfig, AFillPercentThatSmoothsToSolidRockIsRejected)
{
    EXPECT_EQ(fieldRejected(R"({ "fillPercent": 71, "smoothingPasses": 4, "regionSize": 20 })"),
              "floor.caves.fillPercent");
    EXPECT_EQ(fieldRejected(R"({ "fillPercent": -1, "smoothingPasses": 4, "regionSize": 20 })"),
              "floor.caves.fillPercent");
}

TEST(CaveConfig, ANegativeSmoothingPassCountIsRejected)
{
    EXPECT_EQ(fieldRejected(R"({ "fillPercent": 45, "smoothingPasses": -1, "regionSize": 20 })"),
              "floor.caves.smoothingPasses");
}

TEST(CaveConfig, ARegionSizeThatCannotSplitTheFloorIsRejected)
{
    // The floor is 120 wide: sectors wider than half of it would leave a single region.
    EXPECT_EQ(fieldRejected(R"({ "fillPercent": 45, "smoothingPasses": 4, "regionSize": 61 })"),
              "floor.caves.regionSize");
    EXPECT_EQ(fieldRejected(R"({ "fillPercent": 45, "smoothingPasses": 4, "regionSize": 2 })"),
              "floor.caves.regionSize");
}

TEST(CaveConfig, CavesAreInTheDefaultAndShippedGeneratorMix)
{
    EXPECT_GT(FloorSettings::GeneratorWeights{}.caves, 0);
    EXPECT_GT(loadContentDirectory(shippedGameDataDirectory()).settings.floor.generatorWeights.caves, 0);
}

TEST(CaveConfig, AMissingCaveFieldIsNamedByItsFullPath)
{
    EXPECT_EQ(fieldRejected(R"({ "fillPercent": 45, "regionSize": 20 })"), "floor.caves.smoothingPasses");
}

} // namespace
} // namespace dungeon::test
