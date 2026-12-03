// Where the merchant appears: on every 5th floor, in a generated room or region that is neither
// the start's nor the down-stair's.

#include "Support/MerchantTestSupport.h"
#include "Support/Stairs.h"
#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

// Two rooms away from the start and the stair; the merchant must stand in one of them.
const std::vector<std::string> twoRooms = {
    "###########",
    "#@>.......#",
    "#.#######.#",
    "#.#11111#.#",
    "#.#11111#.#",
    "#.#11111#.#",
    "#..11111..#",
    "#.#11111#.#",
    "#.#22222#.#",
    "#.#22222#.#",
    "#.#22222#.#",
    "#.#22222..#",
    "#.#######.#",
    "#.........#",
    "###########",
};

Game stagedMerchantGame(std::uint64_t seed = 42)
{
    StagedOptions options =
        withMerchant(tradeItemsFile(), merchantFile(1, wareJson("potion")), StagedLayout::NumberedRooms);
    options.seed = seed;
    return makeStagedGame(twoRooms, "", options);
}

TEST(MerchantPlacement, TheMerchantIsOnlyOnFloorsThatAreMultiplesOfFive)
{
    Game game = stagedMerchantGame();
    for (int depth = 1; depth <= 11; ++depth) {
        descendEastTo(game, depth);
        EXPECT_EQ(game.merchantPosition().has_value(), depth % 5 == 0) << "depth " << depth;
    }
}

TEST(MerchantPlacement, TheMerchantStandsInARoomAwayFromTheStartAndTheStair)
{
    Game game = stagedMerchantGame();
    descendEastTo(game, 5);

    const Snapshot snapshot = game.snapshot();
    const Region* region = snapshot.floor.regionAt(*game.merchantPosition());
    ASSERT_NE(region, nullptr);
    EXPECT_EQ(region->kind, RegionKind::Room);
}

TEST(MerchantPlacement, ArrivingOnAMerchantFloorIsAnnounced)
{
    Game game = stagedMerchantGame();
    descendEastTo(game, 5);

    EXPECT_EQ(game.messages().back(), "You descend to depth 5.");
    EXPECT_EQ(game.messages()[game.messages().size() - 2],
        "You hear a merchant calling out their wares somewhere on this floor.");
}

TEST(MerchantPlacement, TheSameRunPutsTheMerchantInTheSamePlace)
{
    Game first = stagedMerchantGame(7);
    Game second = stagedMerchantGame(7);
    descendEastTo(first, 5);
    descendEastTo(second, 5);

    EXPECT_EQ(first.merchantPosition(), second.merchantPosition());
}

// Settings whose floors all come from one generator.
Settings onlyGenerator(int FloorSettings::GeneratorWeights::*generator)
{
    Settings settings;
    settings.floor.generatorWeights = {0, 0, 0};
    settings.floor.generatorWeights.*generator = 1;
    return settings;
}

void expectMerchantAwayFromStartAndStair(int FloorSettings::GeneratorWeights::*generator, RegionKind expectedKind)
{
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Game game = makeGame(seed, onlyGenerator(generator));
        for (int depth = 1; depth < 5; ++depth) {
            descendOnce(game);
        }
        const Snapshot snapshot = game.snapshot();
        ASSERT_EQ(snapshot.stats.depth, 5);
        ASSERT_TRUE(game.merchantPosition().has_value()) << "seed " << seed;

        const Position merchant = *game.merchantPosition();
        const Region* region = snapshot.floor.regionAt(merchant);
        ASSERT_NE(region, nullptr) << "seed " << seed;
        EXPECT_EQ(region->kind, expectedKind) << "seed " << seed;
        EXPECT_NE(region, snapshot.floor.regionAt(snapshot.playerPosition)) << "seed " << seed; // the start
        EXPECT_NE(region, snapshot.floor.regionAt(downStairOf(game))) << "seed " << seed;
        EXPECT_EQ(snapshot.floor.tileAt(merchant), Tile::Floor) << "seed " << seed;
    }
}

TEST(MerchantPlacement, OnRoomsAndCorridorsFloorsTheMerchantIsInAnotherRoom)
{
    expectMerchantAwayFromStartAndStair(&FloorSettings::GeneratorWeights::roomsAndCorridors, RegionKind::Room);
}

TEST(MerchantPlacement, OnBspFloorsTheMerchantIsInAnotherRoom)
{
    expectMerchantAwayFromStartAndStair(&FloorSettings::GeneratorWeights::bsp, RegionKind::Room);
}

TEST(MerchantPlacement, OnCaveFloorsTheMerchantIsInAnotherCaveRegion)
{
    expectMerchantAwayFromStartAndStair(&FloorSettings::GeneratorWeights::caves, RegionKind::Cave);
}

TEST(MerchantPlacement, TheMerchantNeverCutsOffTheDownStair)
{
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Game game = makeGame(seed);
        for (int depth = 1; depth < 5; ++depth) {
            descendOnce(game);
        }
        ASSERT_TRUE(game.merchantPosition().has_value());
        Snapshot snapshot = game.snapshot();
        snapshot.floor.setTile(*game.merchantPosition(), Tile::Wall); // the merchant blocks its square
        EXPECT_FALSE(shortestPathSteps(snapshot.floor, snapshot.playerPosition, downStairOf(game)).empty())
            << "seed " << seed;
    }
}

// Two rooms far from the start, so random monsters may be placed in both.
const std::vector<std::string> farRooms = {
    "########################",
    "#@>....................#",
    "#############.#######..#",
    "#############1111111#..#",
    "#############1111111#..#",
    "#############1111111...#",
    "#############1111111#..#",
    "#############2222222#..#",
    "#############2222222#..#",
    "#############2222222...#",
    "#############2222222#..#",
    "########################",
};

int monstersIn(const Snapshot& snapshot, const Region& region)
{
    int count = 0;
    for (const MonsterView& monster : snapshot.monsters) {
        const Region* at = snapshot.floor.regionAt(monster.position);
        count += at != nullptr && at->id == region.id ? 1 : 0;
    }
    return count;
}

TEST(MerchantPlacement, NoMonstersArePlacedInTheMerchantsRoom)
{
    StagedOptions options =
        withMerchant(tradeItemsFile(), merchantFile(1, wareJson("potion")), StagedLayout::NumberedRooms);
    options.monstersPerFloor = 500; // every square that may hold a monster gets one
    Game game = makeStagedGame(farRooms, sentryJson("statue", 's', 0), options);
    game.setPlayerRevealRadius(100); // each new floor is seen whole on arrival
    descendEastTo(game, 5);

    const Snapshot snapshot = game.snapshot();
    const Region* shop = snapshot.floor.regionAt(*game.merchantPosition());
    ASSERT_NE(shop, nullptr);
    EXPECT_EQ(monstersIn(snapshot, *shop), 0);
    for (const Region& region : snapshot.floor.regions()) {
        if (region.id != shop->id) {
            EXPECT_GT(monstersIn(snapshot, region), 0); // the other room does get monsters
        }
    }
}

} // namespace
} // namespace dungeon::test
