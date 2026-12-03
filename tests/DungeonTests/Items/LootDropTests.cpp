// Monsters drop gold and items (from loot.json) where they die.

#include "Support/ItemTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;

const std::vector<std::string> arena = {
    "#######",
    "#@g...#",
    "#>....#",
    "#######",
};

const Position goblinSquare{2, 1};

// A staged fight with a goblin next to you, items.json (potion, dagger) and `lootJson`.
// Combat has started with you first.
StagedFight fightWithLoot(const std::string& lootJson)
{
    StagedFight fight =
        makeStagedFight(arena, StagedMonster{"goblin", 'g'}.json(), withItems(standardItemsFile(), lootJson));
    startCombatWithPlayerFirst(fight);
    return fight;
}

// Kills the 7 HP goblin with one forced blow (15 + 5 hits, 4 + 3 = 7 damage). Loot rolls are
// forced by range, so a test forces them before calling this.
void killTheGoblin(StagedFight& fight)
{
    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{});
    ASSERT_THAT(fight.game.messages(), Contains("The goblin dies."));
}

TEST(LootDrop, AKilledMonsterDropsGoldOnItsSquare)
{
    StagedFight fight = fightWithLoot(R"({ "monsters": { "goblin": { "gold": "2d6" } } })");
    fight.dice.forceDie(6, 3);
    fight.dice.forceDie(6, 4);

    killTheGoblin(fight);

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_EQ(snapshot.items.size(), 1u);
    EXPECT_TRUE(snapshot.items[0].gold);
    EXPECT_EQ(snapshot.items[0].quantity, 7);
    EXPECT_EQ(snapshot.items[0].position, goblinSquare);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(LootDrop, WalkingOverTheDropPutsTheGoldInYourPurse)
{
    StagedFight fight = fightWithLoot(R"({ "monsters": { "goblin": { "gold": "2d6" } } })");
    fight.dice.forceDie(6, 3);
    fight.dice.forceDie(6, 4);
    killTheGoblin(fight);

    fight.game.submit(MoveCommand{Direction::East});
    fight.game.submit(StopMovingCommand{});

    EXPECT_EQ(fight.game.snapshot().stats.gold, 7);
    EXPECT_THAT(fight.game.messages(), Contains("You pick up 7 gold."));
}

TEST(LootDrop, AnItemDropsWhenTheChanceRollSucceeds)
{
    StagedFight fight = fightWithLoot(R"({ "default": { "itemChancePercent": 50,
        "items": [ { "item": "potion", "weight": 1 }, { "item": "dagger", "weight": 3 } ] } })");
    fight.dice.force(1, 100, 50); // 50 <= 50: an item drops
    fight.dice.force(1, 4, 2);    // weights 1 + 3: 2 falls in the dagger's share

    killTheGoblin(fight);

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_EQ(snapshot.items.size(), 1u);
    EXPECT_EQ(snapshot.items[0].name, "Dagger");
    EXPECT_EQ(snapshot.items[0].position, goblinSquare);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(LootDrop, NoItemDropsWhenTheChanceRollFails)
{
    StagedFight fight = fightWithLoot(R"({ "default": { "itemChancePercent": 50,
        "items": [ { "item": "potion" } ] } })");
    fight.dice.force(1, 100, 51);

    killTheGoblin(fight);

    EXPECT_TRUE(fight.game.snapshot().items.empty());
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(LootDrop, AStackDropsWithItsQuantity)
{
    StagedFight fight = fightWithLoot(R"({ "default": { "itemChancePercent": 100,
        "items": [ { "item": "potion", "quantity": 2 } ] } })");
    fight.dice.force(1, 1, 1); // the only entry

    killTheGoblin(fight);

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_EQ(snapshot.items.size(), 1u);
    EXPECT_EQ(snapshot.items[0].name, "Potion of Healing");
    EXPECT_EQ(snapshot.items[0].quantity, 2);
}

TEST(LootDrop, AMonsterWithItsOwnTableIgnoresTheDefault)
{
    StagedFight fight = fightWithLoot(R"({
        "default": { "gold": "1d100" },
        "monsters": { "goblin": { "itemChancePercent": 100, "items": [ { "item": "dagger" } ] } } })");
    fight.dice.force(1, 1, 1);

    killTheGoblin(fight);

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_EQ(snapshot.items.size(), 1u);
    EXPECT_EQ(snapshot.items[0].name, "Dagger");
}

TEST(LootDrop, WithoutLootDataNothingDrops)
{
    StagedFight fight = makeStagedFight(arena, StagedMonster{"goblin", 'g'}.json(), withItems(standardItemsFile()));
    startCombatWithPlayerFirst(fight);

    killTheGoblin(fight);

    EXPECT_TRUE(fight.game.snapshot().items.empty());
}

TEST(LootDrop, AnEntryWithAMinimumDepthDropsOnlyFromThatDepthOn)
{
    const std::vector<std::string> corridor = {
        "####",
        "#@>#",
        "####",
    };
    // Potions from depth 1, daggers (think: deep spell scrolls) only from depth 3; always a drop.
    const std::string loot = R"({ "default": { "itemChancePercent": 100, "items": [
        { "item": "potion" }, { "item": "dagger", "minDepth": 3 } ] } })";
    Game game = makeStagedGame(corridor, StagedMonster{"goblin", 'g'}.json(), withItems(standardItemsFile(), loot));
    const auto dropNames = [&](int drops) {
        std::vector<std::string> names;
        for (int i = 0; i < drops; ++i) {
            game.dropLootFor("goblin", game.snapshot().playerPosition);
        }
        for (const FloorItemView& item : game.snapshot().items) {
            names.push_back(item.name);
        }
        return names;
    };

    EXPECT_THAT(dropNames(40), ::testing::Not(Contains("Dagger")));

    for (int depth = 2; depth <= 3; ++depth) {
        game.submit(MoveCommand{Direction::East});
        game.submit(StopMovingCommand{});
        game.submit(DescendCommand{});
    }
    ASSERT_EQ(game.snapshot().stats.depth, 3);
    EXPECT_THAT(dropNames(40), Contains("Dagger"));
}

} // namespace
} // namespace dungeon::test
