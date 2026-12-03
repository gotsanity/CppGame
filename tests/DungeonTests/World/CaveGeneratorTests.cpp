// Behaviour specific to the cellular-automata cave generator. The guarantees every generator
// shares are in FloorGeneratorGuaranteeTests.cpp.

#include "Support/FloorChecks.h"
#include "World/CaveGenerator.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>

namespace dungeon::test {
namespace {

int walkableSquares(const Floor& floor)
{
    int count = 0;
    for (int y = 0; y < floor.height(); ++y) {
        for (int x = 0; x < floor.width(); ++x) {
            count += floor.isWalkable({x, y}) ? 1 : 0;
        }
    }
    return count;
}

void expectFullyConnected(const GeneratedFloor& generated)
{
    const Floor& floor = generated.floor;
    const Grid<int> distance = pathDistances(floor, generated.start);
    for (int y = 0; y < floor.height(); ++y) {
        for (int x = 0; x < floor.width(); ++x) {
            const Position square{x, y};
            if (floor.isWalkable(square)) {
                ASSERT_NE(distance[square], unreachable) << "square (" << x << ", " << y << ") is cut off";
            }
        }
    }
}

TEST(CaveGenerator, EveryRegionIsACave)
{
    const GeneratedFloor generated = CaveGenerator{}.generate(5, 1, FloorSettings{});
    ASSERT_GE(generated.floor.regions().size(), 2u);
    for (const Region& region : generated.floor.regions()) {
        EXPECT_EQ(region.kind, RegionKind::Cave);
        EXPECT_FALSE(region.tiles.empty());
    }
}

TEST(CaveGenerator, EveryWalkableSquareBelongsToACaveRegion)
{
    const GeneratedFloor generated = CaveGenerator{}.generate(8, 2, FloorSettings{});
    const Floor& floor = generated.floor;
    for (int y = 0; y < floor.height(); ++y) {
        for (int x = 0; x < floor.width(); ++x) {
            if (floor.isWalkable({x, y})) {
                ASSERT_NE(floor.regionAt({x, y}), nullptr) << "square (" << x << ", " << y << ")";
            }
        }
    }
}

TEST(CaveGenerator, TheFloorIsRingedByWall)
{
    const GeneratedFloor generated = CaveGenerator{}.generate(2, 1, FloorSettings{});
    const Floor& floor = generated.floor;
    for (int x = 0; x < floor.width(); ++x) {
        EXPECT_EQ(floor.tileAt({x, 0}), Tile::Wall);
        EXPECT_EQ(floor.tileAt({x, floor.height() - 1}), Tile::Wall);
    }
    for (int y = 0; y < floor.height(); ++y) {
        EXPECT_EQ(floor.tileAt({0, y}), Tile::Wall);
        EXPECT_EQ(floor.tileAt({floor.width() - 1, y}), Tile::Wall);
    }
}

TEST(CaveGenerator, MoreRockInTheNoiseGivesLessOpenGround)
{
    FloorSettings sparse{};
    sparse.caves.fillPercent = 35;
    FloorSettings dense{};
    dense.caves.fillPercent = 52;
    int sparseOpen = 0;
    int denseOpen = 0;
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        sparseOpen += walkableSquares(CaveGenerator{}.generate(seed, 1, sparse).floor);
        denseOpen += walkableSquares(CaveGenerator{}.generate(seed, 1, dense).floor);
    }
    EXPECT_GT(sparseOpen, denseOpen);
}

// Unsmoothed noise is full of tiny isolated pockets, so this leans hard on the connectivity pass.
TEST(CaveGenerator, TheConnectivityPassJoinsEvenUnsmoothedNoise)
{
    FloorSettings settings{};
    settings.caves.smoothingPasses = 0;
    settings.caves.fillPercent = 60;
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        SCOPED_TRACE("seed " + std::to_string(seed));
        expectFullyConnected(CaveGenerator{}.generate(seed, 1, settings));
    }
}

TEST(CaveGenerator, SmallerRegionSizeSplitsTheCaveIntoMoreRegions)
{
    FloorSettings coarse{};
    coarse.caves.regionSize = 30;
    FloorSettings fine{};
    fine.caves.regionSize = 10;
    EXPECT_GT(CaveGenerator{}.generate(4, 1, fine).floor.regions().size(),
              CaveGenerator{}.generate(4, 1, coarse).floor.regions().size());
}

TEST(CaveGenerator, SmallFloorsStillMeetTheGuarantees)
{
    FloorSettings settings{};
    settings.width = 20;
    settings.height = 12;
    settings.caves.regionSize = 10;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        SCOPED_TRACE("seed " + std::to_string(seed));
        const GeneratedFloor generated = CaveGenerator{}.generate(seed, 1, settings);
        expectFullyConnected(generated);
        EXPECT_NE(generated.floor.regionAt(generated.downStair), generated.floor.regionAt(generated.start));
    }
}

} // namespace
} // namespace dungeon::test
