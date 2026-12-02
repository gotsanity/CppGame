#include "Support/TestGame.h"

#include <gtest/gtest.h>

namespace dungeon::test {
namespace {

// Backs the player into the west wall, so there is a long run of open floor to the east.
Position backIntoWestWall(Game& game)
{
    moveRepeatedly(game, Direction::West, game.snapshot().floor.width());
    game.submit(StopMovingCommand{});
    return game.snapshot().playerPosition;
}

TEST(HeldMovement, AHeldMoveStepsAgainOnceEveryMovementInterval)
{
    Game game = makeGame(); // default: 150 ms at 20 ticks per second = every 3 ticks
    const Position start = backIntoWestWall(game);

    game.submit(MoveCommand{Direction::East});
    game.advanceTicks(2);
    EXPECT_EQ(game.snapshot().playerPosition.x, start.x + 1);

    game.advanceTicks(1);
    EXPECT_EQ(game.snapshot().playerPosition.x, start.x + 2);

    game.advanceTicks(9);
    EXPECT_EQ(game.snapshot().playerPosition.x, start.x + 5);
}

TEST(HeldMovement, TheRepeatRateComesFromTheConfiguredInterval)
{
    Settings settings;
    settings.ticksPerSecond = 20;
    settings.moveIntervalMs = 250; // 5 ticks
    Game game = makeGame(42, settings);
    const Position start = backIntoWestWall(game);

    game.submit(MoveCommand{Direction::East});
    game.advanceTicks(10);

    EXPECT_EQ(game.snapshot().playerPosition.x, start.x + 3);
}

TEST(HeldMovement, StoppingEndsTheRepeat)
{
    Game game = makeGame();
    const Position start = backIntoWestWall(game);

    game.submit(MoveCommand{Direction::East});
    game.advanceTicks(3);
    game.submit(StopMovingCommand{});
    game.advanceTicks(30);

    EXPECT_EQ(game.snapshot().playerPosition.x, start.x + 2);
}

TEST(HeldMovement, ANewDirectionReplacesTheHeldOneAndStepsAtOnce)
{
    Game game = makeGame();
    moveRepeatedly(game, Direction::North, game.snapshot().floor.height()); // open floor to the south
    const Position start = backIntoWestWall(game);

    game.submit(MoveCommand{Direction::East});
    game.advanceTicks(1);
    game.submit(MoveCommand{Direction::SouthEast});
    const Position afterTurn = game.snapshot().playerPosition;
    game.advanceTicks(3);

    EXPECT_EQ(afterTurn.x, start.x + 2);
    EXPECT_EQ(game.snapshot().playerPosition, afterTurn + offsetOf(Direction::SouthEast));
}

TEST(HeldMovement, HoldingIntoAWallReportsTheBumpOnlyOnce)
{
    Game game = makeGame();
    backIntoWestWall(game);
    const auto linesBefore = game.messages().size();

    game.submit(MoveCommand{Direction::West});
    game.advanceTicks(30);

    EXPECT_EQ(game.messages().size(), linesBefore + 1);
}

} // namespace
} // namespace dungeon::test
