// Initiative: when combat starts, the player and every aware monster roll d20 + DEX modifier,
// and turns go in that order (highest first). The order is in the snapshot.

#include "Support/CombatTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;

std::vector<std::string> namesInOrder(const CombatView& combat)
{
    std::vector<std::string> names;
    for (const InitiativeView& entry : combat.order) {
        names.push_back(entry.name);
    }
    return names;
}

TEST(Initiative, EveryAwareCombatantRollsD20PlusDexterityAndTheOrderIsHighestFirst)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.dexterity = 14; // +2
    StagedMonster rat{"rat", 'r'};
    rat.dexterity = 8; // -1
    StagedFight fight = makeStagedFight({
        "##########",
        "#@...g...#",
        "#.....r..#",
        "#>.......#",
        "##########",
    }, goblin.json() + ", " + rat.json());
    PlayerCharacter hero = testHero();
    hero.abilities.dexterity = 16; // +3
    fight.game.setPlayerCharacter(hero);

    fight.dice.forceD20(10); // you: 13
    fight.dice.forceD20(9);  // goblin: 11
    fight.dice.forceD20(16); // rat: 15
    fight.game.advanceTicks(1);

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_EQ(snapshot.mode, GameMode::Combat);
    ASSERT_TRUE(snapshot.combat.has_value());
    EXPECT_EQ(namesInOrder(*snapshot.combat), (std::vector<std::string>{"rat", "You", "goblin"}));
    EXPECT_EQ(snapshot.combat->order[0].total, 15);
    EXPECT_EQ(snapshot.combat->order[1].total, 13);
    EXPECT_EQ(snapshot.combat->order[2].total, 11);
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("You roll initiative: 10 + 3 = 13")));
}

TEST(Initiative, UnawareMonstersAreNotInTheOrder)
{
    StagedFight fight = makeStagedFight({
        "############",
        "#@.....g#..#",
        "#.......#.o#",
        "#>.......#.#",
        "############",
    }, StagedMonster{"goblin", 'g'}.json() + ", " + StagedMonster{"orc", 'o'}.json());

    fight.game.advanceTicks(1);

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_TRUE(snapshot.combat.has_value());
    EXPECT_THAT(namesInOrder(*snapshot.combat), ::testing::UnorderedElementsAre("You", "goblin"));
}

TEST(Initiative, ThereIsNoInitiativeOrderWhileExploring)
{
    StagedFight fight = makeStagedFight({
        "##########",
        "#@..#...g#",
        "#>..#....#",
        "##########",
    }, StagedMonster{"goblin", 'g'}.json());

    fight.game.advanceTicks(1);

    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Exploration);
    EXPECT_FALSE(fight.game.snapshot().combat.has_value());
}

TEST(Initiative, WhoeverWinsInitiativeActsFirst)
{
    StagedFight fight = makeStagedFight({
        "########",
        "#@g....#",
        "#>.....#",
        "########",
    }, StagedMonster{"goblin", 'g'}.json());
    fight.game.setPlayerCharacter(testHero());

    fight.dice.forceD20(2);  // you
    fight.dice.forceD20(19); // goblin: it goes first and attacks at once
    fight.dice.forceD20(15); // its attack roll
    fight.game.advanceTicks(1);

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_TRUE(snapshot.combat.has_value());
    EXPECT_EQ(snapshot.combat->activeId, playerCombatant); // back to you after its turn
    EXPECT_EQ(snapshot.combat->round, 1);
    EXPECT_EQ(fight.dice.pending(), 0u);
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("The goblin attacks you")));
}

} // namespace
} // namespace dungeon::test
