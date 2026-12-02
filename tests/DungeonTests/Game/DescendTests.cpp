#include "Support/Stairs.h"

#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

TEST(Descend, ANewGameStartsAtDepthOne)
{
    EXPECT_EQ(makeGame().snapshot().stats.depth, 1);
}

TEST(Descend, OnTheDownStairDescendingGeneratesANewFloorOneDeeper)
{
    Game game = makeGame(5);
    const Floor firstFloor = game.snapshot().floor;
    walkToDownStair(game);
    ASSERT_EQ(game.snapshot().playerPosition, downStairOf(game));

    game.submit(DescendCommand{});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.stats.depth, 2);
    EXPECT_NE(snapshot.floor, firstFloor);
}

TEST(Descend, IsRefusedWhenThePlayerIsNotOnTheDownStair)
{
    Game game = makeGame(5);
    const Snapshot before = game.snapshot();
    ASSERT_NE(before.floor.tileAt(before.playerPosition), Tile::DownStair);

    game.submit(DescendCommand{});

    const Snapshot after = game.snapshot();
    EXPECT_EQ(after.stats.depth, 1);
    EXPECT_EQ(after.floor, before.floor);
    EXPECT_EQ(after.playerPosition, before.playerPosition);
    EXPECT_EQ(game.messages().back(), "There is no way down here.");
}

TEST(Descend, IsIgnoredWhilePaused)
{
    Game game = makeGame(5);
    walkToDownStair(game);
    const Floor firstFloor = game.snapshot().floor;
    game.submit(PauseCommand{});

    game.submit(DescendCommand{});

    EXPECT_EQ(game.snapshot().stats.depth, 1);
    EXPECT_EQ(game.snapshot().floor, firstFloor);
}

TEST(Descend, EachDescentGoesOneLevelDeeperAndIsLogged)
{
    Game game = makeGame(11);

    for (int expectedDepth = 2; expectedDepth <= 5; ++expectedDepth) {
        EXPECT_EQ(descendOnce(game).stats.depth, expectedDepth);
        EXPECT_EQ(game.messages().back(), "You descend to depth " + std::to_string(expectedDepth) + ".");
    }
}

TEST(Descend, TheNewFloorHasOneDownStairAndThePlayerArrivesOnOpenFloor)
{
    Game game = makeGame(3);

    for (int i = 0; i < 3; ++i) {
        const Snapshot snapshot = descendOnce(game);
        EXPECT_EQ(squaresWithTile(snapshot.floor, Tile::DownStair).size(), 1u);
        EXPECT_EQ(snapshot.floor.tileAt(snapshot.playerPosition), Tile::Floor);
        EXPECT_NE(snapshot.floor.regionAt(snapshot.playerPosition), nullptr);
    }
}

TEST(Descend, TheSameSeedProducesTheSameFloorsAllTheWayDown)
{
    Game first = makeGame(21);
    Game second = makeGame(21);

    for (int i = 0; i < 4; ++i) {
        const Snapshot a = descendOnce(first);
        const Snapshot b = descendOnce(second);
        EXPECT_EQ(a.floor, b.floor) << "depth " << a.stats.depth;
        EXPECT_EQ(a.playerPosition, b.playerPosition) << "depth " << a.stats.depth;
    }
}

TEST(Descend, AFloorDependsOnlyOnTheRunAndItsDepthNotOnWhatHappenedAbove)
{
    // One player wanders and bumps walls before taking the stairs; the other walks straight there.
    Game wanderer = makeGame(8);
    Game direct = makeGame(8);
    for (const Direction direction : {Direction::North, Direction::East, Direction::South, Direction::West}) {
        moveRepeatedly(wanderer, direction, 6);
        wanderer.submit(StopMovingCommand{});
        wanderer.advanceTicks(50);
    }

    EXPECT_EQ(descendOnce(wanderer).floor, descendOnce(direct).floor);
}

TEST(Descend, DifferentSeedsGiveDifferentDeeperFloors)
{
    Game first = makeGame(30);
    Game second = makeGame(31);

    EXPECT_NE(descendOnce(first).floor, descendOnce(second).floor);
}

} // namespace
} // namespace dungeon::test
