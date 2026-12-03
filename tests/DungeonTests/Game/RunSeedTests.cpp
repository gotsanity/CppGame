// The run's seed is shown to the player, and starting a new run with it replays the same dungeon.

#include "Support/Stairs.h"
#include "Support/TestGame.h"

#include "Core/ScriptedRandom.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>

namespace dungeon::test {
namespace {

TEST(RunSeed, TheSnapshotShowsTheSeedTheRunWasStartedWith)
{
    EXPECT_EQ(makeGame(1234).snapshot().seed, 1234u);
    EXPECT_EQ(makeGame(18446744073709551615ull).snapshot().seed, 18446744073709551615ull);
}

TEST(RunSeed, TheSeedIsShownDuringCharacterCreation)
{
    Game game{std::make_unique<SeededRandom>(777), loadContentDirectory(fixtureDirectory("characters")),
        StartCharacterCreation{}};

    EXPECT_EQ(game.snapshot().seed, 777u);
}

TEST(RunSeed, ARunWhoseRandomSourceHasNoSeedShowsNone)
{
    Game game{std::make_unique<ScriptedRandom>(5)};

    EXPECT_FALSE(game.snapshot().seed.has_value());
}

TEST(RunSeed, EnteringTheShownSeedInANewRunReproducesTheSameFloors)
{
    Game original = makeGame(9876543210ull);
    Game replay = makeGame(*original.snapshot().seed);

    for (int depth = 1; depth <= 4; ++depth) {
        const Snapshot a = original.snapshot();
        const Snapshot b = replay.snapshot();
        ASSERT_EQ(a.stats.depth, depth);
        EXPECT_EQ(a.floor, b.floor) << "depth " << depth;
        EXPECT_EQ(a.playerPosition, b.playerPosition) << "depth " << depth;
        descendOnce(original);
        descendOnce(replay);
    }
}

} // namespace
} // namespace dungeon::test
