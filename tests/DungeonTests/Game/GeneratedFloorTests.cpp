#include "Support/FloorChecks.h"
#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace dungeon::test {
namespace {

TEST(GeneratedFloor, ANewGameStartsOnAGeneratedFloorWithOneDownStair)
{
    const Snapshot snapshot = makeGame().snapshot();

    EXPECT_EQ(squaresWithTile(snapshot.floor, Tile::DownStair).size(), 1u);
    EXPECT_GE(snapshot.floor.regions().size(), 3u);
}

TEST(GeneratedFloor, ThePlayerStartsInsideARoom)
{
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const Snapshot snapshot = makeGame(seed).snapshot();
        EXPECT_NE(snapshot.floor.regionAt(snapshot.playerPosition), nullptr) << "seed " << seed;
    }
}

TEST(GeneratedFloor, TheSameSeedGivesTheSameFloorAndDifferentSeedsDiffer)
{
    EXPECT_EQ(makeGame(7).snapshot().floor, makeGame(7).snapshot().floor);
    EXPECT_NE(makeGame(7).snapshot().floor, makeGame(8).snapshot().floor);
}

TEST(GeneratedFloor, TheFloorSizeComesFromTheSettings)
{
    Settings settings{};
    settings.floor.width = 90;
    settings.floor.height = 40;

    const Snapshot snapshot = makeGame(3, settings).snapshot();

    EXPECT_EQ(snapshot.floor.width(), 90);
    EXPECT_EQ(snapshot.floor.height(), 40);
}

} // namespace
} // namespace dungeon::test
