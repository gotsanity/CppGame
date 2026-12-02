// Picking items up: by walking onto them or with the pick-up command; 20 slots; stacking.

#include "Support/ItemTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;

const std::vector<std::string> corridor = {
    "#######",
    "#@!...#",
    "#>....#",
    "#######",
};

TEST(Pickup, WalkingOntoAnItemPicksItUp)
{
    Game game = makeStagedGame(corridor, "", withItems(standardItemsFile()));
    game.placeItem("potion", markerOn(corridor, '!'));
    ASSERT_EQ(game.snapshot().items.size(), 1u);

    game.submit(MoveCommand{Direction::East});
    game.submit(StopMovingCommand{});

    const Snapshot snapshot = game.snapshot();
    EXPECT_TRUE(snapshot.items.empty());
    ASSERT_EQ(snapshot.inventory.size(), 1u);
    EXPECT_EQ(snapshot.inventory[0].name, "Potion of Healing");
    EXPECT_EQ(snapshot.inventory[0].quantity, 1);
    EXPECT_THAT(game.messages(), Contains(HasSubstr("You pick up")));
}

TEST(Pickup, ThePickUpCommandTakesWhatIsUnderfoot)
{
    Game game = makeStagedGame(corridor, "", withItems(standardItemsFile()));
    game.placeItem("dagger", markerOn(corridor, '@'));

    game.submit(PickUpCommand{});

    const Snapshot snapshot = game.snapshot();
    EXPECT_TRUE(snapshot.items.empty());
    ASSERT_NE(slotNamed(snapshot, "Dagger"), nullptr);
    EXPECT_THAT(game.messages(), Contains("You pick up the Dagger."));
}

TEST(Pickup, ThePickUpCommandOnAnEmptySquareSaysSo)
{
    Game game = makeStagedGame(corridor, "", withItems(standardItemsFile()));

    game.submit(PickUpCommand{});

    EXPECT_THAT(game.messages(), Contains("There is nothing here to pick up."));
}

TEST(Pickup, PotionsStackInOneSlot)
{
    Game game = makeStagedGame(corridor, "", withItems(standardItemsFile()));
    game.placeItem("potion", markerOn(corridor, '@'), 2);
    game.placeItem("potion", markerOn(corridor, '!'));
    game.submit(PickUpCommand{});

    game.submit(MoveCommand{Direction::East});
    game.submit(StopMovingCommand{});

    const Snapshot snapshot = game.snapshot();
    ASSERT_EQ(snapshot.inventory.size(), 1u);
    EXPECT_EQ(snapshot.inventory[0].quantity, 3);
}

TEST(Pickup, ItemsThatDoNotStackTakeASlotEach)
{
    Game game = makeStagedGame(corridor, "", withItems(standardItemsFile()));
    game.placeItem("dagger", markerOn(corridor, '@'));
    game.placeItem("dagger", markerOn(corridor, '@'));

    game.submit(PickUpCommand{});

    EXPECT_EQ(game.snapshot().inventory.size(), 2u);
}

TEST(Pickup, AFullInventoryRefusesANewItemAndLeavesItOnTheFloor)
{
    Game game = makeStagedGame(corridor, "", withItems(standardItemsFile()));
    for (int i = 0; i < 20; ++i) {
        ASSERT_TRUE(game.giveItem("dagger"));
    }
    game.placeItem("dagger", markerOn(corridor, '!'));

    game.submit(MoveCommand{Direction::East});
    game.submit(StopMovingCommand{});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.inventory.size(), 20u);
    ASSERT_EQ(snapshot.items.size(), 1u);
    EXPECT_EQ(snapshot.items[0].name, "Dagger");
    EXPECT_THAT(game.messages(), Contains("Your pack is full: you leave the Dagger."));
}

TEST(Pickup, AFullInventoryStillTakesMoreOfAStackYouHave)
{
    Game game = makeStagedGame(corridor, "", withItems(standardItemsFile()));
    ASSERT_TRUE(game.giveItem("potion"));
    for (int i = 0; i < 19; ++i) {
        ASSERT_TRUE(game.giveItem("dagger"));
    }
    ASSERT_FALSE(game.giveItem("dagger"));
    game.placeItem("potion", markerOn(corridor, '@'));

    game.submit(PickUpCommand{});

    const Snapshot snapshot = game.snapshot();
    EXPECT_TRUE(snapshot.items.empty());
    EXPECT_EQ(slotNamed(snapshot, "Potion of Healing")->quantity, 2);
}

TEST(Pickup, GoldGoesIntoThePurse)
{
    Game game = makeStagedGame(corridor, "", withItems(standardItemsFile()));
    game.placeGold(markerOn(corridor, '!'), 12);
    ASSERT_EQ(game.snapshot().items.size(), 1u);
    EXPECT_TRUE(game.snapshot().items[0].gold);

    game.submit(MoveCommand{Direction::East});
    game.submit(StopMovingCommand{});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.stats.gold, 12);
    EXPECT_TRUE(snapshot.items.empty());
    EXPECT_TRUE(snapshot.inventory.empty());
    EXPECT_THAT(game.messages(), Contains("You pick up 12 gold."));
}

TEST(Pickup, GoldIsPickedUpEvenWithAFullInventory)
{
    Game game = makeStagedGame(corridor, "", withItems(standardItemsFile()));
    for (int i = 0; i < 20; ++i) {
        ASSERT_TRUE(game.giveItem("dagger"));
    }
    game.placeGold(markerOn(corridor, '@'), 5);

    game.submit(PickUpCommand{});

    EXPECT_EQ(game.snapshot().stats.gold, 5);
}

TEST(Pickup, ItemsShowOnlyOnRevealedSquares)
{
    const std::vector<std::string> longCorridor = {
        "##############",
        "#@.........!.#",
        "#>...........#",
        "##############",
    };
    StagedOptions options = withItems(standardItemsFile());
    options.layout = StagedLayout::Corridor; // reveal radius 3: the far end stays hidden
    Game game = makeStagedGame(longCorridor, "", options);
    game.placeItem("potion", markerOn(longCorridor, '!'));
    game.placeItem("dagger", {3, 1});

    const Snapshot snapshot = game.snapshot();
    ASSERT_EQ(snapshot.items.size(), 1u);
    EXPECT_EQ(snapshot.items[0].name, "Dagger");
}

TEST(Pickup, ItemsLeftOnAFloorAreGoneOnTheNextOne)
{
    Game game = makeStagedGame(corridor, "", withItems(standardItemsFile()));
    game.placeItem("potion", markerOn(corridor, '!'));
    game.submit(MoveCommand{Direction::South}); // onto the stair
    game.submit(StopMovingCommand{});

    game.submit(DescendCommand{});

    EXPECT_TRUE(game.snapshot().items.empty());
}

} // namespace
} // namespace dungeon::test
