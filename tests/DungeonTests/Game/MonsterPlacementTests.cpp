// Placement: every floor gets its monsters when it is created, and they go away with it.

#include "Support/StagedGame.h"
#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <set>
#include <utility>

namespace dungeon::test {
namespace {

TEST(MonsterPlacement, AGeneratedFloorGetsTheConfiguredNumberOfMonstersOnFreeFloorSquares)
{
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        const Game game = makeGameFromFixture("monsters", seed);

        const Snapshot snapshot = game.snapshot();
        ASSERT_EQ(snapshot.monsters.size(), 5u) << "seed " << seed;
        std::set<std::pair<int, int>> squares;
        for (const MonsterView& monster : snapshot.monsters) {
            EXPECT_EQ(snapshot.floor.tileAt(monster.position), Tile::Floor) << "seed " << seed;
            EXPECT_FALSE(monster.position == snapshot.playerPosition) << "seed " << seed;
            EXPECT_FALSE(monster.aware);
            EXPECT_TRUE(squares.insert({monster.position.x, monster.position.y}).second) << "seed " << seed;
        }
        EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    }
}

TEST(MonsterPlacement, NoMonsterStartsWhereItCouldSeeThePlayer)
{
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Game game = makeGameFromFixture("monsters", seed);

        game.advanceTicks(1);

        EXPECT_EQ(game.snapshot().mode, GameMode::Exploration) << "seed " << seed;
    }
}

TEST(MonsterPlacement, TheSameSeedPlacesTheSameMonsters)
{
    Game first = makeGameFromFixture("monsters", 7);
    Game second = makeGameFromFixture("monsters", 7);

    const Snapshot a = first.snapshot();
    const Snapshot b = second.snapshot();
    ASSERT_EQ(a.monsters.size(), b.monsters.size());
    for (std::size_t i = 0; i < a.monsters.size(); ++i) {
        EXPECT_EQ(a.monsters[i].name, b.monsters[i].name);
        EXPECT_EQ(a.monsters[i].position, b.monsters[i].position);
    }
}

TEST(MonsterPlacement, WithoutMonsterDefinitionsFloorsAreEmpty)
{
    const Game game = makeGame();

    EXPECT_TRUE(game.snapshot().monsters.empty());
}

TEST(MonsterPlacement, MonstersGoAwayWithTheirFloor)
{
    Game game = makeStagedGame({
        "##########",
        "#@>.#...g#",
        "##########",
    }, sentryJson("goblin", 'g', 2));
    ASSERT_EQ(game.snapshot().monsters.size(), 1u);

    game.submit(MoveCommand{Direction::East});
    game.submit(StopMovingCommand{});
    game.submit(DescendCommand{});

    EXPECT_EQ(game.snapshot().stats.depth, 2);
    EXPECT_TRUE(game.snapshot().monsters.empty()); // the staged config places none on new floors
}

} // namespace
} // namespace dungeon::test
