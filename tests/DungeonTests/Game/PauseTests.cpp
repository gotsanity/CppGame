#include "Support/TestGame.h"

#include <gtest/gtest.h>

namespace dungeon::test {
namespace {

TEST(Pause, PausedTicksDoNotAdvanceTheSimulation)
{
    Game game = makeGame();
    game.advanceTicks(5);

    game.submit(PauseCommand{});
    game.advanceTicks(40);

    EXPECT_TRUE(game.snapshot().paused);
    EXPECT_EQ(game.snapshot().tick, 5u);
}

TEST(Pause, PausingStopsAHeldMove)
{
    Game game = makeGame();
    moveRepeatedly(game, Direction::West, game.snapshot().floor.width());

    game.submit(MoveCommand{Direction::East});
    const Position whenPaused = game.snapshot().playerPosition;
    game.submit(PauseCommand{});
    game.advanceTicks(30);
    EXPECT_EQ(game.snapshot().playerPosition, whenPaused);

    // The input layer re-sends a still-held key after unpausing; until then the player stays put.
    game.submit(PauseCommand{});
    game.advanceTicks(30);
    EXPECT_EQ(game.snapshot().playerPosition, whenPaused);
}

TEST(Pause, MovesAreIgnoredWhilePaused)
{
    Game game = makeGame();
    const Position start = game.snapshot().playerPosition;

    game.submit(PauseCommand{});
    moveRepeatedly(game, Direction::North, 3);
    moveRepeatedly(game, Direction::West, 3);

    EXPECT_EQ(game.snapshot().playerPosition, start);
}

TEST(Pause, PressingPauseAgainResumesTheSimulation)
{
    Game game = makeGame();

    game.submit(PauseCommand{});
    game.advanceTicks(10);
    game.submit(PauseCommand{});
    game.advanceTicks(4);

    EXPECT_FALSE(game.snapshot().paused);
    EXPECT_EQ(game.snapshot().tick, 4u);
}

} // namespace
} // namespace dungeon::test
