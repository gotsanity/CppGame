// The racial traits other than Keen Senses (see KeenSensesTests.cpp), as data in races.json:
// Halfling Lucky ("rerollNaturalOnes": a natural 1 on the player's attack roll is rerolled once
// and the new roll is used) and Dwarven Resilience ("resistances": ["poison"]: poison damage is
// halved, rounding down). Human Versatile is its +1 to every ability (CharacterTests.cpp).

#include "Support/StagedGame.h"
#include "Support/TestGame.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;
using ::testing::Not;

const AbilityScores average{10, 10, 10, 10, 10, 10};

StagedOptions withRaces()
{
    StagedOptions options;
    options.extraFiles = {
        {"classes.json", fixtureFile("characters", "classes.json")},
        {"races.json", fixtureFile("characters", "races.json")},
        {"items.json", fixtureFile("characters", "items.json")}, // the classes' starting gear
    };
    return options;
}

// A level-1 fighter of `race` (STR 10 or 11: +2 to hit with a 1d8 longsword; AC 18) right next
// to `monster`, which has just spotted them; the player wins initiative.
StagedFight fightAsRace(const std::string& race, const StagedMonster& monster)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, monster.json(), withRaces());
    fight.game.createCharacter({average, "fighter", race});
    fight.dice.forceD20(20); // your initiative
    fight.dice.forceD20(1);  // the monster's
    fight.game.advanceTicks(1);
    return fight;
}

StagedMonster goblin()
{
    StagedMonster monster{"goblin", 'g'};
    monster.hitPoints = 20;
    monster.armourClass = 12;
    return monster;
}

TEST(HalflingLucky, AHalflingRerollsANatural1OnAnAttackRollAndUsesTheNewRoll)
{
    StagedFight fight = fightAsRace("halfling", goblin());
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);

    fight.dice.forceD20(1);    // a natural 1...
    fight.dice.forceD20(15);   // ...rerolled: 15 + 2 = 17 vs AC 12 hits
    fight.dice.forceDie(8, 5); // for 5
    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("Lucky: you reroll a natural 1."));
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("You attack the goblin: 15 + 2 = 17 vs AC 12, hit for 5")));
    ASSERT_EQ(fight.game.snapshot().monsters.size(), 1u);
    EXPECT_EQ(fight.game.snapshot().monsters[0].hitPoints, 15);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(HalflingLucky, AHalflingRerollsOnlyOnce)
{
    StagedFight fight = fightAsRace("halfling", goblin());

    fight.dice.forceD20(1); // a natural 1...
    fight.dice.forceD20(1); // ...rerolled to another 1: it stands and misses
    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("natural 1, miss.")));
    EXPECT_EQ(fight.game.snapshot().monsters[0].hitPoints, 20);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(HalflingLucky, AHumansNatural1IsNotRerolled)
{
    StagedFight fight = fightAsRace("human", goblin());

    fight.dice.forceD20(1); // a natural 1 misses
    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Not(Contains(HasSubstr("reroll"))));
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("natural 1, miss.")));
    EXPECT_EQ(fight.game.snapshot().monsters[0].hitPoints, 20);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

// A spider whose bite (+4 to hit, 1d6+2 poison) hits a race's fighter for 7 (a forced 5 + 2):
// the player wins initiative, misses, and ends the turn.
StagedFight bittenBySpider(const std::string& race, const std::string& damageType)
{
    StagedMonster spider{"spider", 'g'};
    spider.hitPoints = 20;
    spider.damageType = damageType;
    StagedFight fight = fightAsRace(race, spider);
    fight.dice.forceD20(2);    // your attack misses
    fight.game.submit(AttackCommand{});
    fight.dice.forceD20(15);   // the bite hits AC 18 (15 + 4)
    fight.dice.forceDie(6, 5); // for 5 + 2 = 7
    fight.game.submit(EndTurnCommand{});
    return fight;
}

TEST(DwarvenResilience, ADwarfTakesHalfPoisonDamageRoundedDown)
{
    StagedFight fight = bittenBySpider("dwarf", "poison");

    // d10 + CON 12 (+1) = 11 HP, less 7 halved to 3.
    EXPECT_EQ(fight.game.snapshot().stats.hp, 8);
    EXPECT_THAT(fight.game.messages(), Contains("Dwarven Resilience: you resist the poison damage (7 halved to 3)."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(DwarvenResilience, AHumanTakesFullPoisonDamage)
{
    StagedFight fight = bittenBySpider("human", "poison");

    EXPECT_EQ(fight.game.snapshot().stats.hp, 3); // d10 + CON 11 (+0) = 10, less 7
    EXPECT_THAT(fight.game.messages(), Not(Contains(HasSubstr("resist"))));
}

TEST(DwarvenResilience, ADwarfTakesFullDamageOfOtherTypes)
{
    StagedFight fight = bittenBySpider("dwarf", "piercing");

    EXPECT_EQ(fight.game.snapshot().stats.hp, 4); // 11 less 7
    EXPECT_THAT(fight.game.messages(), Not(Contains(HasSubstr("resist"))));
}

} // namespace
} // namespace dungeon::test
