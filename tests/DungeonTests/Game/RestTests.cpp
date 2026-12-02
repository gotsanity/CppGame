// Short and long rests through the facade. A short rest (ShortRestCommand) is allowed once per
// floor, only while no monster is aware of the player; it spends hit dice (d<class hit die> + CON
// modifier each, at least 0) and recharges short-rest resources. Descending the stairs is a long
// rest: full HP, every resource recharged, half the hit dice (at least 1) recovered.

#include "Entities/LimitedResource.h"
#include "Support/CombatTestSupport.h"
#include "Support/StagedGame.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

// A quiet room: the player, the stairs, and no monsters.
const std::vector<std::string> quietRoom{
    "#######",
    "#@...>#",
    "#.....#",
    "#######",
};

// A goblin 'g' three squares away, in plain sight: it spots the player on the first tick.
const std::vector<std::string> watchedRoom{
    "#######",
    "#@..g>#",
    "#.....#",
    "#######",
};

// The test hero (CON 14: +2) at level `level` with a d10 hit die, wounded to `hitPoints`.
PlayerCharacter woundedHero(int hitPoints, int level = 3)
{
    PlayerCharacter hero = testHero();
    hero.level = level;
    hero.hitDie = 10;
    hero.hitPoints = hitPoints;
    return hero;
}

StagedFight quietFight(const PlayerCharacter& hero)
{
    StagedFight fight = makeStagedFight(quietRoom, sentryJson("goblin", 'g', 6));
    fight.game.setPlayerCharacter(hero);
    return fight;
}

bool logContains(const Game& game, const std::string& text)
{
    const std::vector<std::string>& lines = game.messages();
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; });
}

TEST(ShortRest, SpendingAHitDieHealsTheRollPlusTheConModifier)
{
    StagedFight fight = quietFight(woundedHero(5));
    fight.dice.forceDie(10, 6);

    fight.game.submit(ShortRestCommand{1});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.stats.hp, 13); // 5 + (6 + 2)
    EXPECT_EQ(snapshot.stats.hitDice, 2);
    EXPECT_EQ(fight.dice.pending(), 0u);
    EXPECT_TRUE(logContains(fight.game, "Hit die (d10): 6 + 2 = 8 HP."));
}

TEST(ShortRest, IsRefusedWhileAMonsterIsAwareOfYou)
{
    StagedFight fight = makeStagedFight(watchedRoom, sentryJson("goblin", 'g', 6));
    startCombatWithPlayerFirst(fight); // the goblin spots you
    fight.game.setPlayerCharacter(woundedHero(5));
    ASSERT_TRUE(fight.game.snapshot().monsters.front().aware);

    fight.game.submit(ShortRestCommand{1});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 5);
    EXPECT_EQ(fight.game.snapshot().stats.hitDice, 3);
    EXPECT_TRUE(logContains(fight.game, "You can't rest with enemies about."));
}

TEST(ShortRest, IsAllowedWithUnawareMonstersOnTheFloor)
{
    const std::vector<std::string> sleepingGoblin{
        "#########",
        "#@.....>#",
        "#......g#",
        "#########",
    };
    StagedFight fight = makeStagedFight(sleepingGoblin, sentryJson("goblin", 'g', 1));
    fight.game.setPlayerCharacter(woundedHero(5));
    ASSERT_FALSE(fight.game.snapshot().monsters.front().aware);
    fight.dice.forceDie(10, 6);

    fight.game.submit(ShortRestCommand{1});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 13);
}

TEST(ShortRest, IsAllowedOnlyOncePerFloor)
{
    StagedFight fight = quietFight(woundedHero(5));
    fight.dice.forceDie(10, 1);
    fight.game.submit(ShortRestCommand{1});
    ASSERT_EQ(fight.game.snapshot().stats.hp, 8);

    fight.game.submit(ShortRestCommand{1});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 8);
    EXPECT_EQ(fight.game.snapshot().stats.hitDice, 2);
    EXPECT_TRUE(logContains(fight.game, "You have already rested on this floor."));
}

// Descends from the quiet room (the stairs are four squares east of the start).
void descend(StagedFight& fight)
{
    walkSteps(fight.game, {{1, 0}, {1, 0}, {1, 0}, {1, 0}});
    fight.game.submit(DescendCommand{});
    ASSERT_EQ(fight.game.snapshot().stats.depth, 2);
}

TEST(ShortRest, DescendingGivesTheNewFloorItsOwnShortRest)
{
    StagedFight fight = quietFight(woundedHero(5));
    fight.game.submit(ShortRestCommand{0});
    descend(fight);
    PlayerCharacter hurt = fight.game.playerCharacter();
    hurt.hitPoints = 5;
    fight.game.setPlayerCharacter(hurt);
    fight.dice.forceDie(10, 6);

    fight.game.submit(ShortRestCommand{1});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 13);
}

TEST(ShortRest, EachDieHealsAtLeastZeroEvenWithAPoorConstitution)
{
    PlayerCharacter frail = woundedHero(5);
    frail.abilities.constitution = 6; // -2
    frail.hitDie = 6;
    StagedFight fight = quietFight(frail);
    fight.dice.forceDie(6, 1); // 1 - 2: no healing, but no loss either
    fight.dice.forceDie(6, 5); // 5 - 2 = 3

    fight.game.submit(ShortRestCommand{2});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 8);
    EXPECT_EQ(fight.game.snapshot().stats.hitDice, 1);
}

TEST(ShortRest, WithoutACountSpendsDiceUntilHpIsFull)
{
    StagedFight fight = quietFight(woundedHero(5)); // 20 max HP
    fight.dice.forceDie(10, 6); // 13
    fight.dice.forceDie(10, 4); // 19
    fight.dice.forceDie(10, 2); // 20 (capped)

    fight.game.submit(ShortRestCommand{});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 20);
    EXPECT_EQ(fight.game.snapshot().stats.hitDice, 0);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(ShortRest, StopsWhenTheHitDiceRunOut)
{
    StagedFight fight = quietFight(woundedHero(2, 1)); // level 1: one hit die
    fight.dice.forceDie(10, 3);

    fight.game.submit(ShortRestCommand{3});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 7);
    EXPECT_EQ(fight.game.snapshot().stats.hitDice, 0);
}

TEST(ShortRest, RechargesShortRestResourcesButNotLongRestOnes)
{
    PlayerCharacter hero = woundedHero(20);
    hero.resources.grant("second_wind", "Second Wind", 1, Recharge::ShortRest);
    hero.resources.grant("spell_slot_1", "1st-level slots", 2, Recharge::LongRest);
    ASSERT_TRUE(hero.resources.spend("second_wind"));
    ASSERT_TRUE(hero.resources.spend("spell_slot_1"));
    StagedFight fight = quietFight(hero);

    fight.game.submit(ShortRestCommand{0});

    EXPECT_EQ(fight.game.playerCharacter().resources.usesLeft("second_wind"), 1);
    EXPECT_EQ(fight.game.playerCharacter().resources.usesLeft("spell_slot_1"), 1);
}

TEST(ShortRest, ResourcesAndTheRestAreShownInTheSnapshot)
{
    PlayerCharacter hero = woundedHero(20);
    hero.resources.grant("action_surge", "Action Surge", 1, Recharge::ShortRest);
    ASSERT_TRUE(hero.resources.spend("action_surge"));
    StagedFight fight = quietFight(hero);

    const std::vector<LimitedResource> resources = fight.game.snapshot().stats.resources;
    ASSERT_EQ(resources.size(), 1u);
    EXPECT_EQ(resources[0].name, "Action Surge");
    EXPECT_EQ(resources[0].uses, 0);
    EXPECT_EQ(resources[0].maximum, 1);
    EXPECT_TRUE(fight.game.snapshot().stats.shortRestAvailable);

    fight.game.submit(ShortRestCommand{0});

    EXPECT_EQ(fight.game.snapshot().stats.resources[0].uses, 1);
    EXPECT_FALSE(fight.game.snapshot().stats.shortRestAvailable);
}

TEST(LongRest, DescendingRestoresFullHp)
{
    StagedFight fight = quietFight(woundedHero(3));

    descend(fight);

    EXPECT_EQ(fight.game.snapshot().stats.hp, 20);
    EXPECT_TRUE(logContains(fight.game, "You take a long rest"));
}

TEST(LongRest, DescendingRechargesEveryResource)
{
    PlayerCharacter hero = woundedHero(20);
    hero.resources.grant("second_wind", "Second Wind", 1, Recharge::ShortRest);
    hero.resources.grant("spell_slot_1", "1st-level slots", 2, Recharge::LongRest);
    ASSERT_TRUE(hero.resources.spend("second_wind"));
    ASSERT_TRUE(hero.resources.spend("spell_slot_1", 2));
    StagedFight fight = quietFight(hero);

    descend(fight);

    EXPECT_EQ(fight.game.playerCharacter().resources.usesLeft("second_wind"), 1);
    EXPECT_EQ(fight.game.playerCharacter().resources.usesLeft("spell_slot_1"), 2);
}

TEST(LongRest, RecoversHalfTheTotalHitDice)
{
    PlayerCharacter hero = woundedHero(20, 5);
    hero.hitDiceSpent = 5;
    StagedFight fight = quietFight(hero);

    descend(fight);

    EXPECT_EQ(fight.game.snapshot().stats.hitDice, 2); // half of 5, rounded down
}

TEST(LongRest, RecoversAtLeastOneHitDie)
{
    PlayerCharacter hero = woundedHero(20, 1);
    hero.hitDiceSpent = 1;
    StagedFight fight = quietFight(hero);

    descend(fight);

    EXPECT_EQ(fight.game.snapshot().stats.hitDice, 1);
}

TEST(LongRest, NeverRecoversMoreHitDiceThanWereSpent)
{
    PlayerCharacter hero = woundedHero(20, 6);
    hero.hitDiceSpent = 1;
    StagedFight fight = quietFight(hero);

    descend(fight);

    EXPECT_EQ(fight.game.snapshot().stats.hitDice, 6);
}

TEST(LimitedResources, ARegrantRaisesTheMaximumAndAddsTheNewUses)
{
    ResourcePool pool;
    pool.grant("action_surge", "Action Surge", 1, Recharge::ShortRest);
    ASSERT_TRUE(pool.spend("action_surge"));

    pool.grant("action_surge", "Action Surge", 2, Recharge::ShortRest);

    EXPECT_EQ(pool.usesLeft("action_surge"), 1);
    EXPECT_EQ(pool.find("action_surge")->maximum, 2);
    EXPECT_FALSE(pool.spend("action_surge", 2));
    EXPECT_FALSE(pool.spend("unknown"));
}

} // namespace
} // namespace dungeon::test
