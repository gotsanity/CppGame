// The turn economy (5e): on its turn a creature may move up to its speed (30 ft = 6 squares),
// take one action and one bonus action, then the turn ends and the next in initiative acts.

#include "Support/CombatTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::Contains;

// You at the west end of a long hall, a goblin (who sees 20 squares) far to the east; your turn.
StagedFight fightAcrossAHall()
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.detectionRadius = 20;
    StagedFight fight = makeStagedFight({
        "##################",
        "#@..............g#",
        "#>...............#",
        "##################",
    }, goblin.json());
    startCombatWithPlayerFirst(fight);
    return fight;
}

TEST(Turns, YourTurnStartsWithFullMovementAnActionAndABonusAction)
{
    StagedFight fight = fightAcrossAHall();

    const CombatView combat = *fight.game.snapshot().combat;
    EXPECT_EQ(combat.activeId, playerCombatant);
    EXPECT_EQ(combat.movementLeft, 6);
    EXPECT_TRUE(combat.actionAvailable);
    EXPECT_TRUE(combat.bonusActionAvailable);
}

TEST(Turns, YouCanMoveUpToYourSpeedAndNoFurther)
{
    StagedFight fight = fightAcrossAHall();

    moveRepeatedly(fight.game, Direction::East, 7);

    EXPECT_EQ(fight.game.snapshot().playerPosition, (Position{7, 1}));
    EXPECT_EQ(fight.game.snapshot().combat->movementLeft, 0);
    EXPECT_THAT(fight.game.messages(), Contains("You have no movement left this turn."));
}

TEST(Turns, ADiagonalStepCostsOneSquare)
{
    StagedFight fight = fightAcrossAHall();

    fight.game.submit(MoveCommand{Direction::SouthEast});

    EXPECT_EQ(fight.game.snapshot().combat->movementLeft, 5);
}

TEST(Turns, AMoveInCombatIsOneStepAndDoesNotRepeat)
{
    StagedFight fight = fightAcrossAHall();

    fight.game.submit(MoveCommand{Direction::East});
    fight.game.advanceTicks(100);

    EXPECT_EQ(fight.game.snapshot().playerPosition, (Position{2, 1}));
}

TEST(Turns, YouHaveOneActionPerTurn)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.hitPoints = 30;
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, goblin.json());
    startCombatWithPlayerFirst(fight);

    fight.dice.forceD20(2); // a miss
    fight.game.submit(AttackCommand{});
    fight.game.submit(AttackCommand{});
    fight.game.submit(MoveCommand{Direction::East}); // a bump attack needs the action too

    EXPECT_FALSE(fight.game.snapshot().combat->actionAvailable);
    EXPECT_EQ(fight.dice.pending(), 0u);
    EXPECT_EQ(fight.game.snapshot().monsters.at(0).hitPoints, 30);
    EXPECT_THAT(fight.game.messages(), Contains("You have already used your action this turn."));
}

TEST(Turns, YouCanStillMoveAfterAttacking)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.hitPoints = 30;
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, goblin.json());
    startCombatWithPlayerFirst(fight);

    fight.dice.forceD20(2);
    fight.game.submit(AttackCommand{});
    fight.game.submit(MoveCommand{Direction::South});

    EXPECT_EQ(fight.game.snapshot().playerPosition, (Position{1, 2}));
    EXPECT_EQ(fight.game.snapshot().combat->movementLeft, 5);
}

TEST(Turns, EndingYourTurnLetsTheMonstersActThenANewRoundGivesYouEverythingBack)
{
    StagedFight fight = fightAcrossAHall();
    moveRepeatedly(fight.game, Direction::East, 3);
    fight.game.submit(AttackCommand{}); // nothing in reach: the action is kept

    fight.game.submit(EndTurnCommand{});

    const CombatView combat = *fight.game.snapshot().combat;
    EXPECT_EQ(combat.activeId, playerCombatant);
    EXPECT_EQ(combat.round, 2);
    EXPECT_EQ(combat.movementLeft, 6);
    EXPECT_TRUE(combat.actionAvailable);
    EXPECT_THAT(fight.game.messages(), Contains("Round 2: your turn."));
    // The goblin used its turn to close in: it started 15 squares away, you came 3, it went 6.
    EXPECT_EQ(fight.game.snapshot().monsters.at(0).position, (Position{10, 1}));
}

// (Attacking while exploring starts combat instead: see SurpriseTests.cpp.)
TEST(Turns, EndingATurnDoesNothingWhileExploring)
{
    StagedFight fight = makeStagedFight({
        "##########",
        "#@..#...g#",
        "#>..#....#",
        "##########",
    }, StagedMonster{"goblin", 'g'}.json());
    const std::size_t linesBefore = fight.game.messages().size();

    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Exploration);
    EXPECT_EQ(fight.game.messages().size(), linesBefore);
}

} // namespace
} // namespace dungeon::test
