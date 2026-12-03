// Trading with the merchant: walking into it opens the shop; buying and selling move gold.

#include "Support/CombatTestSupport.h"
#include "Support/MerchantTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;

// 'M' marks where the merchant is staged, right next to the player.
const std::vector<std::string> shop = {
    "#######",
    "#@M...#",
    "#>....#",
    "#######",
};

// The trade items (potion 50, dagger 2, sword 15, rock 0), with the merchant selling 3 potions
// and a sword.
Game shopGame(const std::string& wares = wareJson("potion", 3) + ", " + wareJson("sword"))
{
    Game game = makeStagedGame(shop, "", withMerchant(tradeItemsFile(), merchantFile(4, wares)));
    game.placeMerchant(markerOn(shop, 'M'));
    return game;
}

void walkIntoMerchant(Game& game)
{
    game.submit(MoveCommand{Direction::East});
    game.submit(StopMovingCommand{});
}

const ShopOfferView& offerNamed(const Snapshot& snapshot, const std::string& name)
{
    for (const ShopOfferView& offer : snapshot.shop->offers) {
        if (offer.name == name) {
            return offer;
        }
    }
    throw std::invalid_argument{"no offer named " + name};
}

TEST(MerchantTrade, WalkingIntoTheMerchantOpensTheShop)
{
    Game game = shopGame();

    walkIntoMerchant(game);

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Merchant);
    EXPECT_EQ(snapshot.playerPosition, (Position{1, 1})); // the merchant's square stays the merchant's
    EXPECT_EQ(snapshot.merchant, markerOn(shop, 'M'));
    ASSERT_TRUE(snapshot.shop.has_value());
    ASSERT_EQ(snapshot.shop->offers.size(), 2u);
    EXPECT_EQ(snapshot.shop->offers[0].name, "Potion of Healing");
    EXPECT_EQ(snapshot.shop->offers[0].quantity, 3);
    EXPECT_EQ(snapshot.shop->offers[0].price, 50); // the item's value in items.json
    EXPECT_EQ(snapshot.shop->offers[1].name, "Longsword");
    EXPECT_EQ(snapshot.shop->offers[1].price, 15);
    EXPECT_THAT(game.messages(), Contains("The merchant greets you: \"Have a look at my wares.\""));
}

TEST(MerchantTrade, TheShopIsOnlyInTheSnapshotWhileTrading)
{
    Game game = shopGame();
    EXPECT_FALSE(game.snapshot().shop.has_value());

    walkIntoMerchant(game);
    game.submit(LeaveMerchantCommand{});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    EXPECT_FALSE(snapshot.shop.has_value());
    EXPECT_THAT(game.messages(), Contains("You leave the merchant."));
}

TEST(MerchantTrade, BuyingSpendsTheItemsValueInGold)
{
    Game game = shopGame();
    giveGold(game, 60);
    walkIntoMerchant(game);

    game.submit(BuyCommand{0});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.stats.gold, 10);
    const InventorySlotView* potion = slotNamed(snapshot, "Potion of Healing");
    ASSERT_NE(potion, nullptr);
    EXPECT_EQ(potion->quantity, 1);
    EXPECT_EQ(offerNamed(snapshot, "Potion of Healing").quantity, 2);
    EXPECT_THAT(game.messages(), Contains("You buy the Potion of Healing for 50 gold."));
}

TEST(MerchantTrade, BuyingTheLastOfAnOfferRemovesItFromTheShop)
{
    Game game = shopGame();
    giveGold(game, 15);
    walkIntoMerchant(game);

    game.submit(BuyCommand{1}); // the only sword

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.stats.gold, 0);
    ASSERT_EQ(snapshot.shop->offers.size(), 1u);
    EXPECT_EQ(snapshot.shop->offers[0].name, "Potion of Healing");
    EXPECT_NE(slotNamed(snapshot, "Longsword"), nullptr);
}

TEST(MerchantTrade, YouCantBuyWithoutEnoughGold)
{
    Game game = shopGame();
    giveGold(game, 49);
    walkIntoMerchant(game);

    game.submit(BuyCommand{0});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.stats.gold, 49);
    EXPECT_TRUE(snapshot.inventory.empty());
    EXPECT_EQ(offerNamed(snapshot, "Potion of Healing").quantity, 3);
    EXPECT_THAT(game.messages(), Contains("You can't afford the Potion of Healing (50 gold)."));
}

TEST(MerchantTrade, YouCantBuyWithAFullPack)
{
    Game game = shopGame();
    for (int i = 0; i < Inventory::capacity; ++i) {
        ASSERT_TRUE(game.giveItem("dagger")); // daggers don't stack: one slot each
    }
    giveGold(game, 100);
    walkIntoMerchant(game);

    game.submit(BuyCommand{1});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.stats.gold, 100);
    EXPECT_EQ(slotNamed(snapshot, "Longsword"), nullptr);
    EXPECT_EQ(offerNamed(snapshot, "Longsword").quantity, 1);
    EXPECT_THAT(game.messages(), Contains("Your pack is full: you can't carry the Longsword."));
}

TEST(MerchantTrade, AFullPackCanStillTakeMoreOfAStackItHolds)
{
    Game game = shopGame();
    ASSERT_TRUE(game.giveItem("potion"));
    for (int i = 1; i < Inventory::capacity; ++i) {
        ASSERT_TRUE(game.giveItem("dagger"));
    }
    giveGold(game, 50);
    walkIntoMerchant(game);

    game.submit(BuyCommand{0});

    EXPECT_EQ(slotNamed(game.snapshot(), "Potion of Healing")->quantity, 2);
    EXPECT_EQ(game.snapshot().stats.gold, 0);
}

TEST(MerchantTrade, SellingPaysTheSellRatioOfTheValueRoundedDown)
{
    Game game = shopGame(); // the default sell ratio is 0.5
    ASSERT_TRUE(game.giveItem("sword"));
    walkIntoMerchant(game);
    ASSERT_EQ(game.snapshot().shop->sellPrices, std::vector<int>{7}); // 15 x 0.5, rounded down

    game.submit(SellCommand{0});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.stats.gold, 7);
    EXPECT_TRUE(snapshot.inventory.empty());
    EXPECT_THAT(game.messages(), Contains("You sell the Longsword for 7 gold."));
}

TEST(MerchantTrade, SellingFromAStackSellsOne)
{
    Game game = shopGame();
    ASSERT_TRUE(game.giveItem("potion", 3));
    walkIntoMerchant(game);

    game.submit(SellCommand{0});

    EXPECT_EQ(game.snapshot().stats.gold, 25);
    EXPECT_EQ(slotNamed(game.snapshot(), "Potion of Healing")->quantity, 2);
}

TEST(MerchantTrade, SellingPaysLessThanBuying)
{
    Game game = shopGame();
    giveGold(game, 50);
    walkIntoMerchant(game);

    game.submit(BuyCommand{0});
    game.submit(SellCommand{0});

    EXPECT_EQ(game.snapshot().stats.gold, 25);
}

TEST(MerchantTrade, TheMerchantWontBuyWorthlessItems)
{
    Game game = shopGame();
    ASSERT_TRUE(game.giveItem("rock"));
    walkIntoMerchant(game);

    game.submit(SellCommand{0});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.stats.gold, 0);
    EXPECT_NE(slotNamed(snapshot, "Rock"), nullptr);
    EXPECT_THAT(game.messages(), Contains("The merchant has no use for the Rock."));
}

TEST(MerchantTrade, TheSellRatioComesFromConfig)
{
    ContentFiles files{
        {"config.json", R"({ "ticksPerSecond": 20, "moveIntervalMs": 150, "chordWindowMs": 60,
            "monsterWanderIntervalMs": { "min": 500, "max": 1000 }, "monstersPerFloor": 0,
            "merchant": { "sellRatio": 0.2 } })"},
        {"items.json", tradeItemsFile()},
    };
    Game game{std::make_unique<SeededRandom>(1), loadContent(files),
        std::make_unique<StagedFloorGenerator>(shop)};
    game.placeMerchant(markerOn(shop, 'M'));
    ASSERT_TRUE(game.giveItem("sword"));
    walkIntoMerchant(game);

    game.submit(SellCommand{0});

    EXPECT_EQ(game.snapshot().stats.gold, 3); // 15 x 0.2
}

TEST(MerchantTrade, BuyingAndSellingNeedTheShopOpen)
{
    Game game = shopGame();
    giveGold(game, 100);
    ASSERT_TRUE(game.giveItem("sword"));

    game.submit(BuyCommand{0});
    game.submit(SellCommand{0});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.stats.gold, 100);
    EXPECT_EQ(snapshot.inventory.size(), 1u);
    EXPECT_THAT(game.messages(), Contains("There is no one here to trade with."));
}

TEST(MerchantTrade, WhileTradingYouCantWalkAndTimeStandsStill)
{
    Game game = shopGame();
    walkIntoMerchant(game);
    const std::uint64_t tick = game.snapshot().tick;

    game.submit(MoveCommand{Direction::South});
    game.advanceTicks(10);

    EXPECT_EQ(game.snapshot().playerPosition, (Position{1, 1}));
    EXPECT_EQ(game.snapshot().tick, tick);
}

// A goblin that has spotted the player, two squares east of them, with the merchant between.
const std::vector<std::string> shopUnderAttack = {
    "#######",
    "#@Mg..#",
    "#>....#",
    "#######",
};

TEST(MerchantTrade, YouCantTradeInTheMiddleOfAFight)
{
    StagedOptions options = withMerchant(tradeItemsFile(), merchantFile(1, wareJson("potion")));
    StagedFight fight = makeStagedFight(shopUnderAttack, StagedMonster{"goblin", 'g'}.json(), options);
    fight.game.placeMerchant(markerOn(shopUnderAttack, 'M'));
    giveGold(fight.game, 100);
    startCombatWithPlayerFirst(fight, 1);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);

    walkIntoMerchant(fight.game);
    fight.game.submit(BuyCommand{0});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Combat);
    EXPECT_EQ(snapshot.playerPosition, (Position{1, 1}));
    EXPECT_EQ(snapshot.stats.gold, 100);
    EXPECT_THAT(fight.game.messages(), Contains("The merchant won't trade in the middle of a fight."));
    EXPECT_THAT(fight.game.messages(), Contains("You can't trade in the middle of a fight."));
}

TEST(MerchantStock, DeeperMerchantsSellWaresThatNeedDepth)
{
    const std::string wares = wareJson("potion") + ", " + wareJson("sword", 1, 10);
    Game game = makeStagedGame(shop, "", withMerchant(tradeItemsFile(), merchantFile(4, wares)));
    game.placeMerchant(markerOn(shop, 'M'));
    walkIntoMerchant(game);
    ASSERT_EQ(game.snapshot().shop->offers.size(), 1u); // depth 1: no sword yet

    game.submit(LeaveMerchantCommand{});
    while (game.snapshot().stats.depth < 10) {
        game.submit(MoveCommand{Direction::South}); // onto the stair
        game.submit(StopMovingCommand{});
        game.submit(DescendCommand{});
    }
    game.placeMerchant(markerOn(shop, 'M'));
    walkIntoMerchant(game);

    ASSERT_EQ(game.snapshot().shop->offers.size(), 2u);
    EXPECT_EQ(game.snapshot().shop->offers[1].name, "Longsword");
}

TEST(MerchantStock, TheMerchantStocksAtMostStockSizeWares)
{
    const std::string wares = wareJson("potion") + ", " + wareJson("sword") + ", " + wareJson("dagger");
    Game game = makeStagedGame(shop, "", withMerchant(tradeItemsFile(), merchantFile(2, wares)));
    game.placeMerchant(markerOn(shop, 'M'));
    walkIntoMerchant(game);

    EXPECT_EQ(game.snapshot().shop->offers.size(), 2u);
}

} // namespace
} // namespace dungeon::test
