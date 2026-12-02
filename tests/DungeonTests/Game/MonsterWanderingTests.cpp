// Wandering: during exploration each monster steps on its own timer (its wander interval).

#include "Support/StagedGame.h"
#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace dungeon::test {
namespace {

// A walled-off room for the player, and an open hall for the monsters (no line of sight).
const std::vector<std::string> hall = {
    "####################",
    "#@>#...............#",
    "####...............#",
    "#..................#",
    "#.........a........#",
    "#..................#",
    "#.........b........#",
    "#..................#",
    "####################",
};

Position positionOf(const Snapshot& snapshot, const std::string& name)
{
    for (const MonsterView& monster : snapshot.monsters) {
        if (monster.name == name) {
            return monster.position;
        }
    }
    ADD_FAILURE() << "no monster named " << name;
    return {};
}

bool adjacent(Position a, Position b)
{
    return std::abs(a.x - b.x) <= 1 && std::abs(a.y - b.y) <= 1 && !(a == b);
}

TEST(MonsterWandering, AMonsterStaysPutUntilItsTimerRunsOut)
{
    // 500 ms at 20 ticks per second: 10 ticks.
    Game game = makeStagedGame(hall, stagedMonsterJson("ant", 'a', 0, 500));
    const Position start = positionOf(game.snapshot(), "ant");

    game.advanceTicks(9);

    EXPECT_EQ(positionOf(game.snapshot(), "ant"), start);
}

TEST(MonsterWandering, AMonsterStepsOneSquareWhenItsTimerRunsOut)
{
    // In open floor every direction is free, so each timer expiry is exactly one step.
    Game game = makeStagedGame(hall, stagedMonsterJson("ant", 'a', 0, 500));
    const Position start = positionOf(game.snapshot(), "ant");

    game.advanceTicks(10);

    EXPECT_TRUE(adjacent(positionOf(game.snapshot(), "ant"), start));
}

TEST(MonsterWandering, EachMonsterHasItsOwnTimer)
{
    // The ant wanders every 500 ms (10 ticks), the beetle every 1000 ms (20 ticks).
    Game game = makeStagedGame(hall, stagedMonsterJson("ant", 'a', 0, 500) + ", " +
                                         stagedMonsterJson("beetle", 'b', 0, 1000));
    const Position beetleStart = positionOf(game.snapshot(), "beetle");

    game.advanceTicks(10);
    EXPECT_EQ(positionOf(game.snapshot(), "beetle"), beetleStart);

    game.advanceTicks(10);
    EXPECT_TRUE(adjacent(positionOf(game.snapshot(), "beetle"), beetleStart));
}

TEST(MonsterWandering, MonstersStayOnWalkableSquaresAndNeverShareOne)
{
    Game game = makeStagedGame({
        "##########",
        "#@>#.....#",
        "####abcde#",
        "#...fgh..#",
        "##########",
    }, stagedMonsterJson("a", 'a', 0, 50) + ", " + stagedMonsterJson("b", 'b', 0, 50) + ", " +
       stagedMonsterJson("c", 'c', 0, 50) + ", " + stagedMonsterJson("d", 'd', 0, 50) + ", " +
       stagedMonsterJson("e", 'e', 0, 50) + ", " + stagedMonsterJson("f", 'f', 0, 50) + ", " +
       stagedMonsterJson("g", 'g', 0, 50) + ", " + stagedMonsterJson("h", 'h', 0, 50));

    for (int tick = 0; tick < 400; ++tick) {
        game.advanceTicks(1);
        const Snapshot snapshot = game.snapshot();
        std::set<std::pair<int, int>> occupied;
        for (const MonsterView& monster : snapshot.monsters) {
            ASSERT_TRUE(snapshot.floor.isWalkable(monster.position)) << monster.name << " at tick " << tick;
            ASSERT_TRUE(occupied.insert({monster.position.x, monster.position.y}).second)
                << "two monsters share a square at tick " << tick;
            ASSERT_FALSE(monster.position == snapshot.playerPosition);
        }
    }
}

TEST(MonsterWandering, MonstersStopWanderingOnceCombatStarts)
{
    // The goblin spots the player at once; the ant would otherwise wander every 10 ticks.
    Game game = makeStagedGame({
        "####################",
        "#@...g.............#",
        "#>.................#",
        "#.........a........#",
        "####################",
    }, sentryJson("goblin", 'g', 6) + ", " + stagedMonsterJson("ant", 'a', 0, 500));
    game.advanceTicks(1);
    ASSERT_EQ(game.snapshot().mode, GameMode::Combat);
    const Position antAtCombat = positionOf(game.snapshot(), "ant");

    game.advanceTicks(100);

    EXPECT_EQ(positionOf(game.snapshot(), "ant"), antAtCombat);
}

TEST(MonsterWandering, AWanderingMonsterThatWalksIntoViewStartsCombat)
{
    // A one-square-wide corridor: the rat can only wander towards the player or back.
    Game game = makeStagedGame({
        "##############",
        "#@>.........r#",
        "##############",
    }, stagedMonsterJson("rat", 'r', 4, 50));

    for (int i = 0; i < 2000 && game.snapshot().mode == GameMode::Exploration; ++i) {
        game.advanceTicks(1);
    }

    EXPECT_EQ(game.snapshot().mode, GameMode::Combat);
}

} // namespace
} // namespace dungeon::test
