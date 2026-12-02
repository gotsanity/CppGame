// Detection: a monster notices the player within its detection radius AND with a clear line of
// sight; then the game switches to combat, says "Combat!" and drops the held move.

#include "Support/StagedGame.h"
#include "Support/TestGame.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;

const std::string goblinSentry = sentryJson("goblin", 'g', 6);

const MonsterView& onlyMonster(const Snapshot& snapshot)
{
    EXPECT_EQ(snapshot.monsters.size(), 1u);
    return snapshot.monsters.at(0);
}

TEST(MonsterDetection, AMonsterInRadiusBehindAWallDoesNotDetectThePlayer)
{
    Game game = makeStagedGame({
        "#########",
        "#@..#..g#",
        "#...#...#",
        "#>......#",
        "#########",
    }, goblinSentry);

    game.advanceTicks(20);

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    EXPECT_FALSE(onlyMonster(snapshot).aware);
}

TEST(MonsterDetection, AMonsterInRadiusWithLineOfSightDetectsThePlayer)
{
    Game game = makeStagedGame({
        "##########",
        "#@.....g.#",
        "#........#",
        "#>.......#",
        "##########",
    }, goblinSentry);

    game.advanceTicks(1);

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Combat);
    EXPECT_TRUE(onlyMonster(snapshot).aware);
    EXPECT_THAT(game.messages(), Contains(HasSubstr("Combat!")));
}

TEST(MonsterDetection, AMonsterInLineOfSightButOutOfRadiusDoesNotDetectThePlayer)
{
    Game game = makeStagedGame({
        "###########",
        "#@......g.#",
        "#.........#",
        "#>........#",
        "###########",
    }, goblinSentry);

    game.advanceTicks(20);

    EXPECT_EQ(game.snapshot().mode, GameMode::Exploration);
    EXPECT_FALSE(onlyMonster(game.snapshot()).aware);
}

TEST(MonsterDetection, DiagonalSquaresCountAsOneTowardsTheRadius)
{
    Game game = makeStagedGame({
        "##########",
        "#@.......#",
        "#........#",
        "#........#",
        "#........#",
        "#........#",
        "#......g.#",
        "#>.......#",
        "##########",
    }, goblinSentry);

    game.advanceTicks(1);

    EXPECT_EQ(game.snapshot().mode, GameMode::Combat);
}

TEST(MonsterDetection, SteppingOutFromBehindAWallIntoViewStartsCombat)
{
    Game game = makeStagedGame({
        "#########",
        "#@#.....#",
        "#.#.....#",
        "#.....g.#",
        "#>......#",
        "#########",
    }, goblinSentry);
    game.advanceTicks(5);
    ASSERT_EQ(game.snapshot().mode, GameMode::Exploration);

    game.submit(MoveCommand{Direction::South});
    game.submit(StopMovingCommand{});
    game.submit(MoveCommand{Direction::South});
    game.submit(StopMovingCommand{});

    EXPECT_EQ(game.snapshot().mode, GameMode::Combat);
    EXPECT_TRUE(onlyMonster(game.snapshot()).aware);
}

TEST(MonsterDetection, AHeldMoveKeyDoesNotCarryIntoCombat)
{
    // The goblin sees 4 squares; holding East walks the player into its view.
    Game game = makeStagedGame({
        "################",
        "#@............g#",
        "#>.............#",
        "################",
    }, sentryJson("goblin", 'g', 4));

    game.submit(MoveCommand{Direction::East});
    for (int i = 0; i < 100 && game.snapshot().mode == GameMode::Exploration; ++i) {
        game.advanceTicks(1);
    }
    ASSERT_EQ(game.snapshot().mode, GameMode::Combat);
    const Position whereCombatStarted = game.snapshot().playerPosition;
    EXPECT_EQ(whereCombatStarted, (Position{10, 1}));

    game.advanceTicks(60);

    EXPECT_EQ(game.snapshot().playerPosition, whereCombatStarted);
}

TEST(MonsterDetection, OnlyTheMonstersThatSeeThePlayerBecomeAware)
{
    Game game = makeStagedGame({
        "############",
        "#@.....g#..#",
        "#.......#.o#",
        "#>.......#.#",
        "############",
    }, goblinSentry + ", " + sentryJson("orc", 'o', 12));

    game.advanceTicks(1);

    const Snapshot snapshot = game.snapshot();
    ASSERT_EQ(snapshot.mode, GameMode::Combat);
    ASSERT_EQ(snapshot.monsters.size(), 2u);
    for (const MonsterView& monster : snapshot.monsters) {
        EXPECT_EQ(monster.aware, monster.name == "goblin") << monster.name;
    }
}

TEST(MonsterDetection, AnExploringGameShowsEveryMonsterWithItsGlyphAndPosition)
{
    Game game = makeStagedGame({
        "##########",
        "#@...#..g#",
        "#>...#...#",
        "##########",
    }, goblinSentry);

    const Snapshot snapshot = game.snapshot();
    const MonsterView& goblin = onlyMonster(snapshot);
    EXPECT_EQ(goblin.glyph, 'g');
    EXPECT_EQ(goblin.name, "goblin");
    EXPECT_EQ(goblin.position, (Position{8, 1}));
    EXPECT_EQ(goblin.hitPoints, 7);
    EXPECT_EQ(snapshot.mode, GameMode::Exploration);
}

} // namespace
} // namespace dungeon::test
