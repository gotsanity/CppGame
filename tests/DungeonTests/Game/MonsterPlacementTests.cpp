// Placement: every floor gets its monsters when it is created, and they go away with it.

#include "Support/StagedGame.h"
#include "Support/TestData.h"
#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace dungeon::test {
namespace {

// One big room (fully revealed on arrival), so every placed monster shows in the snapshot.
const std::vector<std::string> bigRoom = {
    "##############################",
    "#@>..........................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "##############################",
};

const std::string roster = sentryJson("goblin", 'G', 6) + ", " + sentryJson("kobold", 'K', 6);

Game makeBigRoomGame(std::uint64_t seed)
{
    return makeStagedGame(bigRoom, roster, StagedOptions{StagedLayout::OneRoom, 5, seed});
}

int gridDistance(Position a, Position b)
{
    return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
}

TEST(MonsterPlacement, ANewFloorGetsTheConfiguredNumberOfMonstersOnFreeFloorSquaresAwayFromThePlayer)
{
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        const Snapshot snapshot = makeBigRoomGame(seed).snapshot();

        ASSERT_EQ(snapshot.monsters.size(), 5u) << "seed " << seed;
        std::set<std::pair<int, int>> squares;
        for (const MonsterView& monster : snapshot.monsters) {
            EXPECT_EQ(snapshot.floor.tileAt(monster.position), Tile::Floor) << "seed " << seed;
            EXPECT_GE(gridDistance(monster.position, snapshot.playerPosition), 10) << "seed " << seed;
            EXPECT_FALSE(monster.aware);
            EXPECT_TRUE(squares.insert({monster.position.x, monster.position.y}).second) << "seed " << seed;
        }
        EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    }
}

TEST(MonsterPlacement, TheSameSeedPlacesTheSameMonsters)
{
    const Snapshot a = makeBigRoomGame(7).snapshot();
    const Snapshot b = makeBigRoomGame(7).snapshot();

    ASSERT_EQ(a.monsters.size(), b.monsters.size());
    for (std::size_t i = 0; i < a.monsters.size(); ++i) {
        EXPECT_EQ(a.monsters[i].name, b.monsters[i].name);
        EXPECT_EQ(a.monsters[i].position, b.monsters[i].position);
    }
}

TEST(MonsterPlacement, DescendingReplacesTheMonstersWithTheNewFloors)
{
    Game game = makeBigRoomGame(3);
    std::set<int> firstFloorIds;
    for (const MonsterView& monster : game.snapshot().monsters) {
        firstFloorIds.insert(monster.id);
    }

    game.submit(MoveCommand{Direction::East});
    game.submit(StopMovingCommand{});
    game.submit(DescendCommand{});

    const Snapshot deeper = game.snapshot();
    ASSERT_EQ(deeper.stats.depth, 2);
    ASSERT_EQ(deeper.monsters.size(), 5u);
    for (const MonsterView& monster : deeper.monsters) {
        EXPECT_EQ(firstFloorIds.count(monster.id), 0u) << "a monster followed the player down";
    }
}

TEST(MonsterPlacement, MonstersPlacedOnAFloorStayBehindWhenThePlayerDescends)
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
    EXPECT_TRUE(game.snapshot().monsters.empty()); // monstersPerFloor is 0: the new floor has none
}

TEST(MonsterPlacement, OnGeneratedFloorsNoMonsterStartsWhereItCanSeeThePlayer)
{
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Game game = makeGameFromFixture("monsters", seed);

        game.advanceTicks(1);

        EXPECT_EQ(game.snapshot().mode, GameMode::Exploration) << "seed " << seed;
    }
}

TEST(MonsterPlacement, OnCaveFloorsNoMonsterStartsWhereItCanSeeThePlayer)
{
    std::ifstream rosterFile{fixtureDirectory("monsters") / "monsters.json", std::ios::binary};
    const std::string monstersJson{std::istreambuf_iterator<char>{rosterFile}, std::istreambuf_iterator<char>{}};
    ASSERT_FALSE(monstersJson.empty());
    const std::string cavesOnlyConfig = R"({
        "ticksPerSecond": 20, "moveIntervalMs": 150, "chordWindowMs": 60,
        "monsterWanderIntervalMs": { "min": 500, "max": 1000 },
        "monstersPerFloor": 5,
        "floor": {
            "width": 160, "height": 60, "loopPercent": 20,
            "rooms": { "minSize": 4, "maxSize": 12, "maxRooms": 30, "placementAttempts": 300 },
            "generators": { "caves": 1 }
        }
    })";

    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Game game = makeGameFromContent({{"config.json", cavesOnlyConfig}, {"monsters.json", monstersJson}}, seed);
        const Snapshot start = game.snapshot();
        ASSERT_EQ(start.floor.regionAt(start.playerPosition)->kind, RegionKind::Cave) << "seed " << seed;

        game.advanceTicks(1);

        EXPECT_EQ(game.snapshot().mode, GameMode::Exploration) << "seed " << seed;
    }
}

TEST(MonsterPlacement, WithoutMonsterDefinitionsFloorsAreEmpty)
{
    const Game game = makeGame();

    EXPECT_TRUE(game.snapshot().monsters.empty());
}

} // namespace
} // namespace dungeon::test
