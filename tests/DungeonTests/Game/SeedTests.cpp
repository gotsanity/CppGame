#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <set>
#include <utility>

namespace dungeon::test {
namespace {

TEST(Seed, TheSameSeedGivesTheSameStartingPosition)
{
    for (std::uint64_t seed : {1u, 7u, 42u, 1234u}) {
        EXPECT_EQ(makeGame(seed).snapshot().playerPosition, makeGame(seed).snapshot().playerPosition)
            << "seed " << seed;
    }
}

TEST(Seed, DifferentSeedsVaryTheStartingPosition)
{
    std::set<std::pair<int, int>> starts;
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        const Position start = makeGame(seed).snapshot().playerPosition;
        starts.insert({start.x, start.y});
    }

    EXPECT_GT(starts.size(), 1u);
}

TEST(Seed, ThePlayerAlwaysStartsOnOpenFloor)
{
    for (std::uint64_t seed = 0; seed < 50; ++seed) {
        const Snapshot snapshot = makeGame(seed).snapshot();
        EXPECT_EQ(snapshot.floor.tileAt(snapshot.playerPosition), Tile::Floor) << "seed " << seed;
    }
}

} // namespace
} // namespace dungeon::test
