// Player-initiated combat and the surprise round: attacking a monster that hasn't noticed you
// (by walking into it or with the attack command) starts combat, and that monster is surprised:
// it loses its first turn.

#include "Support/CombatTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;
using ::testing::Not;

const MonsterView* findMonster(const Snapshot& snapshot, const std::string& name)
{
    for (const MonsterView& monster : snapshot.monsters) {
        if (monster.name == name) {
            return &monster;
        }
    }
    return nullptr;
}

// A monster that never notices you on its own (detection radius 0): it stays unaware until attacked.
StagedMonster oblivious(const std::string& id, char glyph)
{
    StagedMonster monster{id, glyph};
    monster.detectionRadius = 0;
    return monster;
}

StagedFight goblinNextToYou()
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, oblivious("goblin", 'g').json());
    fight.game.setPlayerCharacter(testHero());
    return fight;
}

TEST(Surprise, WalkingIntoAnUnawareMonsterStartsCombat)
{
    StagedFight fight = goblinNextToYou();
    fight.game.advanceTicks(5);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Exploration);

    fight.dice.forceD20(20); // your initiative
    fight.dice.forceD20(1);  // the goblin's
    fight.dice.forceD20(2);  // your attack: 2 + 5 misses AC 12
    fight.game.submit(MoveCommand{Direction::East});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Combat);
    EXPECT_TRUE(findMonster(snapshot, "goblin")->aware);
    EXPECT_EQ(snapshot.playerPosition, (Position{1, 1}));
    EXPECT_THAT(fight.game.messages(), Contains("Combat!"));
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("You attack the goblin")));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(Surprise, ASurprisedMonsterThatWinsInitiativeLosesItsFirstTurn)
{
    StagedFight fight = goblinNextToYou();

    fight.dice.forceD20(1);  // your initiative
    fight.dice.forceD20(20); // the goblin's: it would act first
    fight.dice.forceD20(2);  // your attack misses
    fight.game.submit(MoveCommand{Direction::East});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 20);
    EXPECT_TRUE(fight.game.snapshot().combat.has_value());
    EXPECT_EQ(fight.game.snapshot().combat->activeId, playerCombatant);
    EXPECT_THAT(fight.game.messages(), Contains("The goblin is surprised and loses its turn."));
    EXPECT_EQ(fight.dice.pending(), 0u);

    fight.dice.forceD20(15);   // round 2, the goblin's attack: 15 + 4 hits AC 16
    fight.dice.forceDie(6, 1); // 1 + 2 = 3
    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 17);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(Surprise, ASurprisedMonsterThatActsAfterYouLosesItsTurnInTheFirstRound)
{
    StagedFight fight = goblinNextToYou();

    fight.dice.forceD20(20); // your initiative
    fight.dice.forceD20(1);  // the goblin's
    fight.dice.forceD20(2);  // your attack misses
    fight.game.submit(MoveCommand{Direction::East});
    fight.game.submit(EndTurnCommand{}); // round 1, the goblin's turn: it is surprised

    EXPECT_EQ(fight.game.snapshot().stats.hp, 20);
    EXPECT_EQ(fight.game.snapshot().combat->round, 2);
    EXPECT_THAT(fight.game.messages(), Contains("The goblin is surprised and loses its turn."));

    fight.dice.forceD20(15);
    fight.dice.forceDie(6, 1);
    fight.game.submit(EndTurnCommand{}); // round 2: it attacks

    EXPECT_EQ(fight.game.snapshot().stats.hp, 17);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(Surprise, HoldingAMoveIntoAnUnawareMonsterAttacksItOnceAndStopsYou)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@..g.#",
        "#>....#",
        "#######",
    }, oblivious("goblin", 'g').json());
    fight.game.setPlayerCharacter(testHero());

    fight.dice.forceD20(20); // your initiative
    fight.dice.forceD20(1);  // the goblin's
    fight.dice.forceD20(2);  // your attack misses
    fight.game.submit(MoveCommand{Direction::East}); // to (2, 1)
    fight.game.advanceTicks(30);                     // on to (3, 1), then into the goblin

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Combat);
    EXPECT_EQ(snapshot.playerPosition, (Position{3, 1}));
    EXPECT_EQ(findMonster(snapshot, "goblin")->position, (Position{4, 1}));
    EXPECT_EQ(fight.dice.pending(), 0u);

    fight.game.submit(EndTurnCommand{}); // the held key doesn't carry into the fight
    EXPECT_EQ(fight.game.snapshot().playerPosition, (Position{3, 1}));
}

TEST(Surprise, TheAttackCommandStartsCombatWithASurpriseAttackToo)
{
    StagedFight fight = goblinNextToYou();

    fight.dice.forceD20(1);  // your initiative
    fight.dice.forceD20(20); // the goblin's
    fight.dice.forceD20(15); // your attack: 15 + 5 hits AC 12
    fight.dice.forceDie(8, 1); // 1 + 3 = 4 damage
    fight.game.submit(AttackCommand{});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Combat);
    EXPECT_EQ(findMonster(snapshot, "goblin")->hitPoints, 3);
    EXPECT_EQ(snapshot.stats.hp, 20);
    EXPECT_THAT(fight.game.messages(), Contains("You catch the goblin by surprise!"));
    EXPECT_THAT(fight.game.messages(), Contains("The goblin is surprised and loses its turn."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(Surprise, TheAttackCommandCanNameAnUnawareTarget)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#o....#",
        "#>....#",
        "#######",
    }, oblivious("goblin", 'g').json() + ", " + oblivious("orc", 'o').json());
    fight.game.setPlayerCharacter(testHero());
    const int orcId = findMonster(fight.game.snapshot(), "orc")->id;

    fight.dice.forceD20(20); // your initiative
    fight.dice.forceD20(1);  // the orc's
    fight.dice.forceD20(2);  // your attack misses
    fight.game.submit(AttackCommand{orcId});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_TRUE(findMonster(snapshot, "orc")->aware);
    EXPECT_FALSE(findMonster(snapshot, "goblin")->aware); // the bystander hasn't noticed
    ASSERT_TRUE(snapshot.combat.has_value());
    EXPECT_EQ(snapshot.combat->order.size(), 2u);
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("You attack the orc")));
}

TEST(Surprise, AnAttackCommandWithNothingInReachDoesNotStartCombat)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@..g.#",
        "#>....#",
        "#######",
    }, oblivious("goblin", 'g').json());

    fight.game.submit(AttackCommand{});

    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Exploration);
    EXPECT_EQ(fight.game.messages().back(), "There is nothing in reach to attack.");
}

TEST(Surprise, KillingTheSurprisedMonsterWithTheOpeningBlowEndsTheFight)
{
    StagedFight fight = goblinNextToYou();

    fight.dice.forceD20(20);   // your initiative
    fight.dice.forceD20(1);    // the goblin's
    fight.dice.forceD20(15);   // hit
    fight.dice.forceDie(8, 8); // 8 + 3 = 11: more than its 7 HP
    fight.game.submit(MoveCommand{Direction::East});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    EXPECT_EQ(findMonster(snapshot, "goblin"), nullptr);
    EXPECT_THAT(fight.game.messages(), Contains("The goblin dies."));
}

TEST(Surprise, AMonsterThatSpotsYouFirstIsNotSurprised)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, StagedMonster{"goblin", 'g'}.json());
    fight.game.setPlayerCharacter(testHero());

    fight.dice.forceD20(1);    // your initiative
    fight.dice.forceD20(20);   // the goblin's: it acts first
    fight.dice.forceD20(15);   // its attack hits
    fight.dice.forceDie(6, 1); // 3 damage
    fight.game.advanceTicks(1); // it spots you

    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Combat);
    EXPECT_EQ(fight.game.snapshot().stats.hp, 17);
    EXPECT_THAT(fight.game.messages(), Not(Contains(HasSubstr("surprise"))));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(Surprise, AttackingAMonsterAlreadyInTheFightIsNoSurprise)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, StagedMonster{"goblin", 'g'}.json());
    startCombatWithPlayerFirst(fight);

    fight.dice.forceD20(2); // your attack misses
    fight.game.submit(AttackCommand{});
    fight.dice.forceD20(15);
    fight.dice.forceDie(6, 1);
    fight.game.submit(EndTurnCommand{}); // the goblin's turn: it attacks

    EXPECT_EQ(fight.game.snapshot().stats.hp, 17);
    EXPECT_THAT(fight.game.messages(), Not(Contains(HasSubstr("surprise"))));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(Surprise, AnUnawareMonsterAttackedMidFightJoinsItSurprised)
{
    // The goblin spots you and starts the fight; the orc beside you hasn't noticed anything.
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#o....#",
        "#>....#",
        "#######",
    }, StagedMonster{"goblin", 'g'}.json() + ", " + oblivious("orc", 'o').json());
    startCombatWithPlayerFirst(fight);
    const int orcId = findMonster(fight.game.snapshot(), "orc")->id;

    fight.dice.forceD20(2);  // your attack on the orc (with advantage: it hasn't noticed you) misses
    fight.dice.forceD20(2);
    fight.dice.forceD20(10); // the orc's initiative: after you, before the goblin
    fight.game.submit(AttackCommand{orcId});
    EXPECT_THAT(fight.game.messages(), Contains("You catch the orc by surprise!"));

    fight.dice.forceD20(15);   // the goblin's attack hits
    fight.dice.forceDie(6, 1); // 3 damage; the orc does nothing
    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 17);
    EXPECT_THAT(fight.game.messages(), Contains("The orc is surprised and loses its turn."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

} // namespace
} // namespace dungeon::test
