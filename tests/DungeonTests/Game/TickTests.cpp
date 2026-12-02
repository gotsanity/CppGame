#include "Support/TestGame.h"

#include <gtest/gtest.h>

namespace dungeon::test {
namespace {

TEST(Ticks, ANewGameStartsAtTickZero)
{
    EXPECT_EQ(makeGame().snapshot().tick, 0u);
}

TEST(Ticks, AdvancingTicksAccumulatesInTheSnapshot)
{
    Game game = makeGame();

    game.advanceTicks(20);
    game.advanceTicks(3);

    EXPECT_EQ(game.snapshot().tick, 23u);
}

} // namespace
} // namespace dungeon::test
