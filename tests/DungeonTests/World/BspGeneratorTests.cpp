// Behaviour specific to the BSP generator. The guarantees every generator shares are in
// FloorGeneratorGuaranteeTests.cpp.

#include "Support/FloorChecks.h"
#include "World/BspGenerator.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace dungeon::test {
namespace {

int totalLoops(int loopPercent)
{
    const BspGenerator generator;
    FloorSettings settings{};
    settings.loopPercent = loopPercent;
    int loops = 0;
    for (std::uint64_t seed = 0; seed < 15; ++seed) {
        loops += countLoops(generator.generate(seed, 1, settings).floor);
    }
    return loops;
}

TEST(BspGenerator, AHigherLoopPercentAddsMoreLoops)
{
    EXPECT_GT(totalLoops(60), totalLoops(10));
}

TEST(BspGenerator, EveryRegionIsARoomWithinTheConfiguredSizes)
{
    FloorSettings settings{};
    settings.rooms.minSize = 5;
    settings.rooms.maxSize = 8;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const GeneratedFloor generated = BspGenerator{}.generate(seed, 1, settings);
        ASSERT_GE(generated.floor.regions().size(), 3u);
        for (const Region& region : generated.floor.regions()) {
            EXPECT_EQ(region.kind, RegionKind::Room);
            // A rectangular room of 5..8 squares a side.
            EXPECT_GE(region.tiles.size(), 25u) << "seed " << seed;
            EXPECT_LE(region.tiles.size(), 64u) << "seed " << seed;
        }
    }
}

TEST(BspGenerator, RoomsAreSpreadOverTheWholeFloor)
{
    // The whole map is split into sections, each holding a room, so every quarter of a default
    // floor has some room in it.
    const FloorSettings settings{};
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const GeneratedFloor generated = BspGenerator{}.generate(seed, 1, settings);
        bool quarter[2][2] = {};
        for (const Region& region : generated.floor.regions()) {
            for (const Position tile : region.tiles) {
                quarter[tile.x * 2 / settings.width][tile.y * 2 / settings.height] = true;
            }
        }
        EXPECT_TRUE(quarter[0][0] && quarter[0][1] && quarter[1][0] && quarter[1][1]) << "seed " << seed;
    }
}

TEST(BspGenerator, TheStartIsInsideARoom)
{
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const GeneratedFloor generated = BspGenerator{}.generate(seed, 1, FloorSettings{});
        EXPECT_NE(generated.floor.regionAt(generated.start), nullptr) << "seed " << seed;
    }
}

} // namespace
} // namespace dungeon::test
