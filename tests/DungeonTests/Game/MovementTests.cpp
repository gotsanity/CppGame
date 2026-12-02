#include "Support/TestGame.h"

#include <gtest/gtest.h>

namespace dungeon::test {
namespace {

TEST(Movement, MovingIntoAWallDoesNotChangePosition)
{
    Game game = makeGame();
    const int roomHeight = game.snapshot().floor.height();

    // Walk north far enough that the player must end up pressed against the top wall.
    moveRepeatedly(game, Direction::North, roomHeight);
    const Position againstWall = game.snapshot().playerPosition;

    game.submit(MoveCommand{Direction::North});

    EXPECT_EQ(game.snapshot().playerPosition, againstWall);
    EXPECT_EQ(game.snapshot().floor.tileAt(againstWall + offsetOf(Direction::North)), Tile::Wall);
}

TEST(Movement, MovingOntoOpenFloorStepsOneSquare)
{
    Game game = makeGame();
    const Position start = game.snapshot().playerPosition;
    ASSERT_EQ(game.snapshot().floor.tileAt(start), Tile::Floor);

    // Back the player into the west wall first so the square to the east is known to be open floor.
    moveRepeatedly(game, Direction::West, game.snapshot().floor.width());
    const Position againstWall = game.snapshot().playerPosition;

    game.submit(MoveCommand{Direction::East});

    EXPECT_EQ(game.snapshot().playerPosition, (Position{againstWall.x + 1, againstWall.y}));
}

TEST(Movement, BumpingIntoAWallIsReportedInTheMessageLog)
{
    Game game = makeGame();
    moveRepeatedly(game, Direction::North, game.snapshot().floor.height());
    const auto linesBefore = game.messages().size();

    game.submit(MoveCommand{Direction::North});

    ASSERT_EQ(game.messages().size(), linesBefore + 1);
    EXPECT_EQ(game.messages().back(), "You bump into a wall.");
}

} // namespace
} // namespace dungeon::test
