// Monsters show in the snapshot only on revealed squares.

#include "Support/StagedGame.h"
#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

// A corridor (no rooms): the player reveals 3 squares around them. The ant is 2 squares away
// (revealed at the start), the beetle 10 (hidden). Neither notices the player (radius 0).
const std::vector<std::string> corridor = {
    "#################",
    "#@.a.........b.>#",
    "#################",
};

const std::string bugs = sentryJson("ant", 'a', 0) + ", " + sentryJson("beetle", 'b', 0);

bool shows(const Snapshot& snapshot, const std::string& name)
{
    for (const MonsterView& monster : snapshot.monsters) {
        if (monster.name == name) {
            return true;
        }
    }
    return false;
}

TEST(MonsterVisibility, AMonsterOnAnUnrevealedSquareIsLeftOutOfTheSnapshot)
{
    const Game game = makeStagedGame(corridor, bugs, StagedOptions{StagedLayout::Corridor});

    const Snapshot snapshot = game.snapshot();
    EXPECT_TRUE(shows(snapshot, "ant"));
    EXPECT_FALSE(shows(snapshot, "beetle"));
}

TEST(MonsterVisibility, AMonsterAppearsOnceThePlayerRevealsItsSquare)
{
    Game game = makeStagedGame({
        "#################",
        "#@...........b.>#",
        "#################",
    }, sentryJson("beetle", 'b', 0), StagedOptions{StagedLayout::Corridor});
    ASSERT_FALSE(shows(game.snapshot(), "beetle"));

    // From x = 10 the beetle at x = 13 is within the reveal radius of 3.
    for (int step = 0; step < 9; ++step) {
        game.submit(MoveCommand{Direction::East});
        game.submit(StopMovingCommand{});
    }

    EXPECT_TRUE(shows(game.snapshot(), "beetle"));
}

TEST(MonsterVisibility, AMonsterMovingThroughRevealedSquaresStaysVisible)
{
    // A small pocket the player reveals entirely from where they stand; the ant wanders in it
    // every tick.
    Game game = makeStagedGame({
        "#######",
        "#..@..#",
        "#.....#",
        "#.a..>#",
        "#######",
    }, stagedMonsterJson("ant", 'a', 0, 50), StagedOptions{StagedLayout::Corridor});
    const Position antStart{2, 3};

    bool moved = false;
    for (int tick = 0; tick < 100; ++tick) {
        game.advanceTicks(1);
        const Snapshot snapshot = game.snapshot();
        ASSERT_EQ(snapshot.monsters.size(), 1u) << "tick " << tick;
        moved = moved || !(snapshot.monsters[0].position == antStart);
    }
    EXPECT_TRUE(moved);
}

} // namespace
} // namespace dungeon::test
