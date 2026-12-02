// Which generator builds each floor: a weighted roll that is a pure function of the floor seed
// and depth (World/FloorGeneratorSelection.h).

#include "World/FloorGeneratorSelection.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <set>
#include <string>
#include <string_view>

namespace dungeon::test {
namespace {

std::string_view chosen(std::uint64_t seed, int depth, const FloorSettings& settings = {})
{
    return chooseFloorGenerator(seed, depth, settings).name;
}

TEST(FloorGeneratorSelection, TheSameSeedAndDepthAlwaysChooseTheSameGenerator)
{
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        for (int depth = 1; depth <= 5; ++depth) {
            EXPECT_EQ(chosen(seed, depth), chosen(seed, depth)) << "seed " << seed << ", depth " << depth;
        }
    }
}

TEST(FloorGeneratorSelection, FloorsOfOneRunCanUseDifferentGenerators)
{
    std::set<std::string_view> used;
    for (int depth = 1; depth <= 20; ++depth) {
        used.insert(chosen(1, depth));
    }
    EXPECT_GE(used.size(), 2u);
}

TEST(FloorGeneratorSelection, AZeroWeightGeneratorIsNeverChosen)
{
    FloorSettings settings{};
    settings.generatorWeights.roomsAndCorridors = 0;
    settings.generatorWeights.bsp = 1;
    settings.generatorWeights.caves = 0;
    for (std::uint64_t seed = 0; seed < 50; ++seed) {
        EXPECT_EQ(chosen(seed, 1, settings), "bsp") << "seed " << seed;
    }
}

TEST(FloorGeneratorSelection, WeightsSetHowOftenEachGeneratorIsChosen)
{
    FloorSettings settings{};
    settings.generatorWeights.roomsAndCorridors = 3;
    settings.generatorWeights.bsp = 1;
    settings.generatorWeights.caves = 0;
    int roomsAndCorridors = 0;
    for (std::uint64_t seed = 0; seed < 400; ++seed) {
        roomsAndCorridors += chosen(seed, 1, settings) == "roomsAndCorridors" ? 1 : 0;
    }
    // About three in four.
    EXPECT_GT(roomsAndCorridors, 250);
    EXPECT_LT(roomsAndCorridors, 350);
}

TEST(FloorGeneratorSelection, CavesAreOneOfTheChoicesAndBuildCaveFloors)
{
    FloorSettings settings{};
    settings.generatorWeights.roomsAndCorridors = 0;
    settings.generatorWeights.bsp = 0;
    settings.generatorWeights.caves = 1;
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        EXPECT_EQ(chosen(seed, 1, settings), "caves") << "seed " << seed;
        for (const Region& region : generateFloor(seed, 1, settings).floor.regions()) {
            EXPECT_EQ(region.kind, RegionKind::Cave) << "seed " << seed;
        }
    }
}

TEST(FloorGeneratorSelection, TheChosenGeneratorBuildsTheFloor)
{
    const FloorSettings settings{};
    const FloorGeneratorOption& option = chooseFloorGenerator(9, 2, settings);
    EXPECT_EQ(generateFloor(9, 2, settings), option.generator.generate(9, 2, settings));
}

} // namespace
} // namespace dungeon::test
