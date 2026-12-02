// Attack resolution (5e): d20 + ability modifier + proficiency against AC; a roll equal to AC
// hits; a natural 1 always misses; a natural 20 always hits and doubles the damage dice. Damage
// is weapon dice + the ability modifier. The log shows the roll against AC and the damage.

#include "Support/CombatTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;

// You (the test hero: +5 to hit, 1d8+3) next to a goblin with `armourClass` and 30 HP; your turn.
StagedFight fightNextToGoblin(int armourClass)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.armourClass = armourClass;
    goblin.hitPoints = 30;
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, goblin.json());
    startCombatWithPlayerFirst(fight);
    return fight;
}

int goblinHitPoints(const Game& game)
{
    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.monsters.size(), 1u);
    return snapshot.monsters.at(0).hitPoints;
}

TEST(Attack, ARollEqualToTheTargetsArmourClassHits)
{
    StagedFight fight = fightNextToGoblin(12);

    fight.dice.forceD20(7);    // 7 + 5 = 12
    fight.dice.forceDie(8, 2); // 2 + 3 = 5 damage
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 25);
    EXPECT_EQ(fight.dice.pending(), 0u);
    EXPECT_THAT(fight.game.messages(),
        Contains("You attack the goblin: 7 + 5 = 12 vs AC 12, hit for 5 (1d8+3: 2 + 3)."));
}

TEST(Attack, ARollOneBelowTheArmourClassMisses)
{
    StagedFight fight = fightNextToGoblin(12);

    fight.dice.forceD20(6); // 6 + 5 = 11
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 30);
    EXPECT_THAT(fight.game.messages(), Contains("You attack the goblin: 6 + 5 = 11 vs AC 12, miss."));
}

TEST(Attack, ANatural1MissesEvenWhenTheTotalBeatsTheArmourClass)
{
    StagedFight fight = fightNextToGoblin(5);

    fight.dice.forceD20(1); // 1 + 5 = 6, over AC 5
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 30);
    EXPECT_THAT(fight.game.messages(), Contains("You attack the goblin: 1 + 5 = 6 vs AC 5, natural 1, miss."));
}

TEST(Attack, ANatural20HitsAnyArmourClassAndDoublesTheDamageDiceButNotTheModifier)
{
    StagedFight fight = fightNextToGoblin(30);

    fight.dice.forceD20(20);   // 20 + 5 = 25, under AC 30
    fight.dice.forceDie(8, 3);
    fight.dice.forceDie(8, 5); // 3 + 5 + 3 = 11
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 19);
    EXPECT_EQ(fight.dice.pending(), 0u);
    EXPECT_THAT(fight.game.messages(),
        Contains("You attack the goblin: 20 + 5 = 25 vs AC 30, natural 20, critical hit for 11 (2d8+3: 3 + 5 + 3)."));
}

TEST(Attack, TheAttackBonusAndDamageComeFromThePlayersAbilitiesProficiencyAndWeapon)
{
    StagedFight fight = fightNextToGoblin(12);
    PlayerCharacter rogue = testHero();
    rogue.abilities.dexterity = 18; // +4
    rogue.proficiencyBonus = 3;
    rogue.unarmed = Weapon{"Rapier", DiceExpression{1, 6, 0}, Ability::Dexterity};
    fight.game.setPlayerCharacter(rogue);

    fight.dice.forceD20(5);    // 5 + 4 + 3 = 12
    fight.dice.forceDie(6, 6); // 6 + 4 = 10
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 20);
    EXPECT_THAT(fight.game.messages(), Contains("You attack the goblin: 5 + 7 = 12 vs AC 12, hit for 10 (1d6+4: 6 + 4)."));
}

TEST(Attack, MovingIntoAMonsterAttacksIt)
{
    StagedFight fight = fightNextToGoblin(12);

    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(MoveCommand{Direction::East});

    EXPECT_EQ(goblinHitPoints(fight.game), 23);
    EXPECT_EQ(fight.game.snapshot().playerPosition, (Position{1, 1}));
    EXPECT_EQ(fight.game.snapshot().combat->movementLeft, 6); // attacking costs the action, not movement
}

TEST(Attack, AnAttackCommandCanNameItsTarget)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.hitPoints = 30;
    StagedMonster orc{"orc", 'o'};
    orc.hitPoints = 30;
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#o....#",
        "#>....#",
        "#######",
    }, goblin.json() + ", " + orc.json());
    startCombatWithPlayerFirst(fight, 2);
    int orcId = 0;
    for (const MonsterView& monster : fight.game.snapshot().monsters) {
        if (monster.name == "orc") {
            orcId = monster.id;
        }
    }

    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{orcId});

    for (const MonsterView& monster : fight.game.snapshot().monsters) {
        EXPECT_EQ(monster.hitPoints, monster.name == "orc" ? 23 : 30) << monster.name;
    }
}

TEST(Attack, AnAttackWithNothingInReachIsRefused)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@..g.#",
        "#>....#",
        "#######",
    }, StagedMonster{"goblin", 'g'}.json());
    startCombatWithPlayerFirst(fight);

    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("There is nothing in reach to attack."));
    EXPECT_TRUE(fight.game.snapshot().combat->actionAvailable);
}

TEST(Attack, AMonsterAttacksWithItsOwnToHitBonusAndDamageDice)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.toHit = 4;
    goblin.damage = "1d6+2";
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, goblin.json());
    startCombatWithPlayerFirst(fight); // the hero has 20 HP, AC 16

    fight.dice.forceD20(12);   // 12 + 4 = 16
    fight.dice.forceDie(6, 3); // 3 + 2 = 5
    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 15);
    EXPECT_THAT(fight.game.messages(), Contains("The goblin attacks you: 12 + 4 = 16 vs AC 16, hit for 5 (1d6+2: 3 + 2)."));
}

TEST(Attack, AMonstersNatural1Misses)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.toHit = 20;
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, goblin.json());
    startCombatWithPlayerFirst(fight);

    fight.dice.forceD20(1);
    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 20);
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("natural 1, miss.")));
}

} // namespace
} // namespace dungeon::test
