// Behaviour specific to the room placement + MST generator. The guarantees every generator shares
// are in FloorGeneratorGuaranteeTests.cpp.

#include "Support/FloorChecks.h"
#include "World/RoomsAndCorridorsGenerator.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace dungeon::test {
namespace {

int totalLoops(int loopPercent)
{
    const RoomsAndCorridorsGenerator generator;
    FloorSettings settings{};
    settings.loopPercent = loopPercent;
    int loops = 0;
    for (std::uint64_t seed = 0; seed < 15; ++seed) {
        loops += countLoops(generator.generate(seed, 1, settings).floor);
    }
    return loops;
}

TEST(RoomsAndCorridorsGenerator, AHigherLoopPercentAddsMoreLoops)
{
    EXPECT_GT(totalLoops(60), totalLoops(10));
}

TEST(RoomsAndCorridorsGenerator, EveryRegionIsARoom)
{
    const GeneratedFloor generated = RoomsAndCorridorsGenerator{}.generate(5, 1, FloorSettings{});
    ASSERT_GE(generated.floor.regions().size(), 3u);
    for (const Region& region : generated.floor.regions()) {
        EXPECT_EQ(region.kind, RegionKind::Room);
        EXPECT_FALSE(region.tiles.empty());
    }
}

TEST(RoomsAndCorridorsGenerator, TheStartIsInsideARoom)
{
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const GeneratedFloor generated = RoomsAndCorridorsGenerator{}.generate(seed, 1, FloorSettings{});
        EXPECT_NE(generated.floor.regionAt(generated.start), nullptr) << "seed " << seed;
    }
}

} // namespace
} // namespace dungeon::test
