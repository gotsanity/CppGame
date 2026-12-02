// Using items from the inventory (potions heal, shown with their dice) and dropping them.

#include "Support/ItemTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;

const std::vector<std::string> room = {
    "#######",
    "#@....#",
    "#>....#",
    "#######",
};

PlayerCharacter woundedHero(int hitPoints)
{
    PlayerCharacter hero = testHero(); // 20 max HP
    hero.hitPoints = hitPoints;
    return hero;
}

TEST(UseItem, APotionHealsByItsDiceAndTheLogShowsThem)
{
    StagedFight fight = makeStagedFight(room, "", withItems(standardItemsFile()));
    fight.game.setPlayerCharacter(woundedHero(10));
    ASSERT_TRUE(fight.game.giveItem("potion", 2));

    fight.dice.forceDie(4, 3);
    fight.dice.forceDie(4, 1);
    fight.game.submit(UseItemCommand{0});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.stats.hp, 16); // 3 + 1 + 2
    ASSERT_EQ(snapshot.inventory.size(), 1u);
    EXPECT_EQ(snapshot.inventory[0].quantity, 1);
    EXPECT_THAT(fight.game.messages(),
        Contains("You drink the Potion of Healing and regain 6 hit points (2d4+2: 3 + 1 + 2)."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(UseItem, TheLastPotionOfAStackEmptiesTheSlot)
{
    StagedFight fight = makeStagedFight(room, "", withItems(standardItemsFile()));
    fight.game.setPlayerCharacter(woundedHero(10));
    ASSERT_TRUE(fight.game.giveItem("potion"));

    fight.game.submit(UseItemCommand{0});

    EXPECT_TRUE(fight.game.snapshot().inventory.empty());
}

TEST(UseItem, HealingStopsAtMaximumHitPoints)
{
    StagedFight fight = makeStagedFight(room, "", withItems(standardItemsFile()));
    fight.game.setPlayerCharacter(woundedHero(18));
    ASSERT_TRUE(fight.game.giveItem("potion"));

    fight.dice.forceDie(4, 4);
    fight.dice.forceDie(4, 4);
    fight.game.submit(UseItemCommand{0});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 20);
    EXPECT_THAT(fight.game.messages(),
        Contains("You drink the Potion of Healing and regain 2 hit points (2d4+2: 4 + 4 + 2)."));
}

TEST(UseItem, AnItemWithNoUseIsRefused)
{
    Game game = makeStagedGame(room, "", withItems(standardItemsFile()));
    ASSERT_TRUE(game.giveItem("dagger"));

    game.submit(UseItemCommand{0});

    EXPECT_EQ(game.snapshot().inventory.size(), 1u);
    EXPECT_THAT(game.messages(), Contains("You can't use the Dagger."));
}

TEST(UseItem, AnEmptySlotIsRefused)
{
    Game game = makeStagedGame(room, "", withItems(standardItemsFile()));

    game.submit(UseItemCommand{3});

    EXPECT_THAT(game.messages(), Contains("There is nothing in that slot."));
}

TEST(DropItem, DroppingPutsTheWholeStackUnderfoot)
{
    Game game = makeStagedGame(room, "", withItems(standardItemsFile()));
    ASSERT_TRUE(game.giveItem("dagger"));
    ASSERT_TRUE(game.giveItem("potion", 3));

    game.submit(DropItemCommand{1});

    const Snapshot snapshot = game.snapshot();
    ASSERT_EQ(snapshot.inventory.size(), 1u);
    EXPECT_EQ(snapshot.inventory[0].name, "Dagger");
    ASSERT_EQ(snapshot.items.size(), 1u);
    EXPECT_EQ(snapshot.items[0].name, "Potion of Healing");
    EXPECT_EQ(snapshot.items[0].quantity, 3);
    EXPECT_EQ(snapshot.items[0].position, snapshot.playerPosition);
    EXPECT_THAT(game.messages(), Contains("You drop 3 x Potion of Healing."));
}

TEST(DropItem, ADroppedItemCanBePickedUpAgain)
{
    Game game = makeStagedGame(room, "", withItems(standardItemsFile()));
    ASSERT_TRUE(game.giveItem("dagger"));
    game.submit(DropItemCommand{0});

    game.submit(PickUpCommand{});

    EXPECT_EQ(game.snapshot().inventory.size(), 1u);
    EXPECT_TRUE(game.snapshot().items.empty());
}

TEST(DropItem, AnEmptySlotIsRefused)
{
    Game game = makeStagedGame(room, "", withItems(standardItemsFile()));

    game.submit(DropItemCommand{0});

    EXPECT_TRUE(game.snapshot().items.empty());
    EXPECT_THAT(game.messages(), Contains("There is nothing in that slot."));
}

// --- In combat ---

const std::vector<std::string> arena = {
    "#######",
    "#@.g..#",
    "#>....#",
    "#######",
};

TEST(UseItemInCombat, DrinkingAPotionCostsYourAction)
{
    StagedFight fight = makeStagedFight(arena, StagedMonster{"goblin", 'g'}.json(), withItems(standardItemsFile()));
    startCombatWithPlayerFirst(fight);
    fight.game.setPlayerCharacter(woundedHero(10));
    ASSERT_TRUE(fight.game.giveItem("potion", 2));

    fight.game.submit(UseItemCommand{0});

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_TRUE(snapshot.combat.has_value());
    EXPECT_FALSE(snapshot.combat->actionAvailable);
    EXPECT_GT(snapshot.stats.hp, 10);
}

TEST(UseItemInCombat, WithNoActionLeftThePotionIsKept)
{
    StagedFight fight = makeStagedFight(arena, StagedMonster{"goblin", 'g'}.json(), withItems(standardItemsFile()));
    startCombatWithPlayerFirst(fight);
    fight.game.setPlayerCharacter(woundedHero(10));
    ASSERT_TRUE(fight.game.giveItem("potion", 2));
    fight.game.submit(UseItemCommand{0});
    const int hpAfterFirst = fight.game.snapshot().stats.hp;

    fight.game.submit(UseItemCommand{0});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.stats.hp, hpAfterFirst);
    EXPECT_EQ(snapshot.inventory[0].quantity, 1);
    EXPECT_THAT(fight.game.messages(), Contains("You have already used your action this turn."));
}

TEST(PickupInCombat, SteppingOntoAnItemPicksItUp)
{
    StagedFight fight = makeStagedFight(arena, StagedMonster{"goblin", 'g'}.json(), withItems(standardItemsFile()));
    startCombatWithPlayerFirst(fight);
    fight.game.placeItem("potion", {1, 2}); // on the stair, south of you
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);

    fight.game.submit(MoveCommand{Direction::South});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.inventory.size(), 1u);
    EXPECT_TRUE(snapshot.combat->actionAvailable); // picking up is free
}

} // namespace
} // namespace dungeon::test
