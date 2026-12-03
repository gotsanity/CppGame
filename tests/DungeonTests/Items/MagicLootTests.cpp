// Depth-scaled magic loot (loot.json "magic" bands): deeper drops are magic more often, with a
// higher +N and more and rarer properties; rolls stay deterministic from the seeded source.
// The merchant's stock rolls magic the same way, and the buy path keeps it.

#include "Support/MagicItemTestSupport.h"
#include "Support/MerchantTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;

// Every kill drops a longsword. Depths 1-4: 20% magic, always +1, mostly no property; depth 5+:
// 60% magic, +1 to +3, up to two properties.
const std::string depthBandsLoot = R"({
    "default": { "itemChancePercent": 100, "items": [ { "item": "longsword" } ] },
    "magic": { "valuePerEnhancement": 100, "bands": [
        { "minDepth": 1, "chancePercent": 20, "enhancementWeights": [0, 1], "propertyCountWeights": [3, 1] },
        { "minDepth": 5, "chancePercent": 60, "enhancementWeights": [0, 2, 2, 1], "propertyCountWeights": [1, 2, 2] }
    ] } })";

const std::vector<std::string> corridor = {
    "####",
    "#@>#",
    "####",
};

// What `drops` longsword drops look like at `depth`, from a game seeded with `seed`.
std::vector<FloorItemView> sampleDrops(int depth, int drops, std::uint64_t seed = 7)
{
    StagedOptions options = withMagic(depthBandsLoot);
    options.seed = seed;
    Game game = makeStagedGame(corridor, StagedMonster{"goblin", 'g'}.json(), options);
    descendEastTo(game, depth);
    for (int i = 0; i < drops; ++i) {
        game.dropLootFor("goblin", game.snapshot().playerPosition);
    }
    return game.snapshot().items;
}

struct LootSummary {
    int magic = 0;
    int highestBonus = 0;
    int mostProperties = 0;
    int totalProperties = 0;
    bool frost = false; // the rare property (minDepth 5)
};

LootSummary summarise(const std::vector<FloorItemView>& drops)
{
    LootSummary summary;
    for (const FloorItemView& drop : drops) {
        const int properties = static_cast<int>(drop.properties.size());
        summary.magic += drop.enhancement > 0 || properties > 0 ? 1 : 0;
        summary.highestBonus = std::max(summary.highestBonus, drop.enhancement);
        summary.mostProperties = std::max(summary.mostProperties, properties);
        summary.totalProperties += properties;
        summary.frost = summary.frost
            || std::find(drop.properties.begin(), drop.properties.end(), "Frost") != drop.properties.end();
    }
    return summary;
}

constexpr int samples = 400;

TEST(MagicLoot, ShallowDropsAreRarelyMagicAndNeverBetterThanTheShallowBand)
{
    const LootSummary shallow = summarise(sampleDrops(1, samples));

    EXPECT_GT(shallow.magic, samples * 10 / 100);
    EXPECT_LT(shallow.magic, samples * 30 / 100);
    EXPECT_EQ(shallow.highestBonus, 1);
    EXPECT_EQ(shallow.mostProperties, 1);
    EXPECT_FALSE(shallow.frost);
}

TEST(MagicLoot, DeepDropsAreMagicMoreOftenWithHigherBonusesAndMoreAndRarerProperties)
{
    const LootSummary shallow = summarise(sampleDrops(1, samples));
    const LootSummary deep = summarise(sampleDrops(6, samples));

    EXPECT_GT(deep.magic, samples * 50 / 100);
    EXPECT_LT(deep.magic, samples * 70 / 100);
    EXPECT_GT(deep.magic, shallow.magic);
    EXPECT_EQ(deep.highestBonus, 3); // never past the cap
    EXPECT_EQ(deep.mostProperties, 2);
    EXPECT_GT(deep.totalProperties, 2 * shallow.totalProperties);
    EXPECT_TRUE(deep.frost);
}

TEST(MagicLoot, TheSameSeedRollsTheSameLoot)
{
    std::vector<std::string> first;
    std::vector<std::string> second;
    for (const FloorItemView& drop : sampleDrops(6, 50, 99)) {
        first.push_back(drop.name);
    }
    for (const FloorItemView& drop : sampleDrops(6, 50, 99)) {
        second.push_back(drop.name);
    }
    EXPECT_EQ(first, second);
}

TEST(MagicLoot, AForcedRollMakesTheExactItem)
{
    StagedFight fight = makeStagedFight(corridor, StagedMonster{"goblin", 'g'}.json(), withMagic(depthBandsLoot));
    const Position here = fight.game.snapshot().playerPosition;
    fight.dice.force(1, 1, 1);    // the table's only entry: the longsword
    fight.dice.force(1, 100, 20); // 20 <= 20%: magic
    fight.dice.force(1, 1, 1);    // enhancement weights [0, 1]: +1
    fight.dice.force(1, 4, 4);    // property-count weights [3, 1]: 4 is one property
    fight.dice.force(1, 3, 2);    // flaming, vampiric, swift (frost is too deep): vampiric

    fight.game.dropLootFor("goblin", here);

    ASSERT_EQ(fight.game.snapshot().items.size(), 1u);
    EXPECT_EQ(fight.game.snapshot().items[0].name, "Longsword +1 (Vampiric)");
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(MagicLoot, AFailedMagicRollDropsAPlainItem)
{
    StagedFight fight = makeStagedFight(corridor, StagedMonster{"goblin", 'g'}.json(), withMagic(depthBandsLoot));
    fight.dice.force(1, 1, 1);
    fight.dice.force(1, 100, 21); // 21 > 20%: mundane

    fight.game.dropLootFor("goblin", fight.game.snapshot().playerPosition);

    EXPECT_EQ(fight.game.snapshot().items.at(0).name, "Longsword");
    EXPECT_EQ(fight.dice.pending(), 0u);
}

// --- The merchant ---------------------------------------------------------------------------------

const std::vector<std::string> shop = {
    "#######",
    "#@M...#",
    "#>....#",
    "#######",
};

// Every ware is +1 Flaming (the only weapon property here); +N is worth 100 gold, Flaming 200.
Game magicShop()
{
    StagedOptions options = withMerchant(magicGearItems(), merchantFile(1, wareJson("longsword")));
    options.extraFiles.emplace("properties.json", R"({ "properties": [
        { "id": "flaming", "name": "Flaming", "kinds": ["weapon"], "value": 200,
          "effect": { "onHitDamage": { "dice": "1d6", "type": "fire" } } } ] })");
    options.extraFiles.emplace("loot.json", R"({ "magic": { "valuePerEnhancement": 100, "bands": [
        { "minDepth": 1, "chancePercent": 100, "enhancementWeights": [0, 1], "propertyCountWeights": [0, 1] } ] } })");
    Game game = makeStagedGame(shop, "", options);
    game.placeMerchant(markerOn(shop, 'M'));
    return game;
}

void walkIntoMerchant(Game& game)
{
    game.submit(MoveCommand{Direction::East});
    game.submit(StopMovingCommand{});
}

TEST(MagicLoot, TheMerchantSellsMagicItemsPricedByTheirMagic)
{
    Game game = magicShop();
    walkIntoMerchant(game);

    const ShopOfferView offer = game.snapshot().shop->offers.at(0);
    EXPECT_EQ(offer.name, "Longsword +1 (Flaming)");
    EXPECT_EQ(offer.price, 315); // 15 + 100 + 200
    EXPECT_EQ(offer.description, "+1 to hit and damage; Flaming: +1d6 fire damage on a hit");
}

TEST(MagicLoot, BuyingAMagicItemKeepsItsMagicAndSellingItPaysForIt)
{
    Game game = magicShop();
    giveGold(game, 315);
    walkIntoMerchant(game);

    game.submit(BuyCommand{0});

    EXPECT_EQ(game.snapshot().stats.gold, 0);
    EXPECT_EQ(game.snapshot().inventory.at(0).name, "Longsword +1 (Flaming)");
    EXPECT_THAT(game.messages(), Contains("You buy the Longsword +1 (Flaming) for 315 gold."));
    EXPECT_EQ(game.snapshot().shop->sellPrices.at(0), 157); // 315 x 0.5, rounded down
}

} // namespace
} // namespace dungeon::test
