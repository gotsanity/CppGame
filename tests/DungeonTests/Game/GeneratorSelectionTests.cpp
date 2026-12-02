// The game builds each floor with a generator chosen by the "generators" weights in config.json.

#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>

namespace dungeon::test {
namespace {

std::string configWithGenerators(const std::string& generatorsJson)
{
    return R"({
        "ticksPerSecond": 20, "moveIntervalMs": 150, "chordWindowMs": 60,
        "monsterWanderIntervalMs": { "min": 500, "max": 1000 },
        "floor": {
            "width": 80, "height": 40, "loopPercent": 20,
            "rooms": { "minSize": 4, "maxSize": 10, "maxRooms": 15, "placementAttempts": 200 },
            "generators": )" +
           generatorsJson + "}}";
}

Floor firstFloor(const std::string& generatorsJson, std::uint64_t seed)
{
    return makeGameFromConfigJson(configWithGenerators(generatorsJson), seed).snapshot().floor;
}

TEST(GeneratorSelection, EachFloorIsBuiltByOneOfTheWeightedGeneratorsAndBothGetUsed)
{
    int roomsAndCorridors = 0;
    int bsp = 0;
    for (std::uint64_t seed = 0; seed < 16; ++seed) {
        const Floor onlyRooms = firstFloor(R"({ "roomsAndCorridors": 1 })", seed);
        const Floor onlyBsp = firstFloor(R"({ "bsp": 1 })", seed);
        ASSERT_NE(onlyRooms, onlyBsp) << "seed " << seed;

        const Floor mixed = firstFloor(R"({ "roomsAndCorridors": 1, "bsp": 1 })", seed);
        if (mixed == onlyRooms) {
            ++roomsAndCorridors;
        }
        else if (mixed == onlyBsp) {
            ++bsp;
        }
        else {
            ADD_FAILURE() << "seed " << seed << ": the floor matches neither generator";
        }
    }
    EXPECT_GT(roomsAndCorridors, 0);
    EXPECT_GT(bsp, 0);
}

TEST(GeneratorSelection, ACavesWeightMakesTheGameBuildCaveFloors)
{
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        const Floor floor = firstFloor(R"({ "caves": 1 })", seed);
        ASSERT_FALSE(floor.regions().empty());
        for (const Region& region : floor.regions()) {
            EXPECT_EQ(region.kind, RegionKind::Cave) << "seed " << seed;
        }
    }
}

TEST(GeneratorSelection, TheSameSeedAndWeightsGiveTheSameFloor)
{
    const std::string weights = R"({ "roomsAndCorridors": 2, "bsp": 3 })";
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        EXPECT_EQ(firstFloor(weights, seed), firstFloor(weights, seed)) << "seed " << seed;
    }
}

} // namespace
} // namespace dungeon::test
