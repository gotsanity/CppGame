// How fights go: monsters approach and attack on their turns; dead monsters are removed; combat
// ends when no aware hostile remains; monsters that spot you mid-fight join it; at 0 HP you die.

#include "Support/CombatTestSupport.h"

#include "World/LineOfSight.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;

const MonsterView* findMonster(const Snapshot& snapshot, const std::string& name)
{
    for (const MonsterView& monster : snapshot.monsters) {
        if (monster.name == name) {
            return &monster;
        }
    }
    return nullptr;
}

TEST(CombatFlow, AMonsterApproachesAndAttacksOnItsTurn)
{
    StagedFight fight = makeStagedFight({
        "#########",
        "#@...g..#",
        "#>......#",
        "#########",
    }, StagedMonster{"goblin", 'g'}.json());
    startCombatWithPlayerFirst(fight);

    fight.dice.forceD20(15);   // its attack: 15 + 4 hits AC 16
    fight.dice.forceDie(6, 1); // 1 + 2 = 3
    fight.game.submit(EndTurnCommand{});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(gridDistance(findMonster(snapshot, "goblin")->position, snapshot.playerPosition), 1);
    EXPECT_EQ(snapshot.stats.hp, 17);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(CombatFlow, AMonsterWalksAroundAWallToReachYou)
{
    // You step north into the pocket behind the wall. Heading straight at you would leave the
    // goblin stuck against the wall at (3, 1); it has to come round by the bottom row.
    StagedFight fight = makeStagedFight({
        "#######",
        "#.#...#",
        "#.#...#",
        "#@...g#",
        "#>....#",
        "#######",
    }, StagedMonster{"goblin", 'g'}.json());
    startCombatWithPlayerFirst(fight);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);
    moveRepeatedly(fight.game, Direction::North, 2);

    fight.game.submit(EndTurnCommand{});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(gridDistance(findMonster(snapshot, "goblin")->position, snapshot.playerPosition), 1);
}

TEST(CombatFlow, KillingTheLastAwareMonsterEndsCombat)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, StagedMonster{"goblin", 'g'}.json()); // 7 HP
    startCombatWithPlayerFirst(fight);

    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4); // 4 + 3 = 7
    fight.game.submit(AttackCommand{});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    EXPECT_FALSE(snapshot.combat.has_value());
    EXPECT_TRUE(snapshot.monsters.empty());
    EXPECT_THAT(fight.game.messages(), Contains("The goblin dies."));
    EXPECT_THAT(fight.game.messages(), Contains("The fight is over."));
}

TEST(CombatFlow, AfterCombatRealTimeMovementResumes)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, StagedMonster{"goblin", 'g'}.json());
    startCombatWithPlayerFirst(fight);
    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{});
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Exploration);

    fight.game.submit(MoveCommand{Direction::East});
    fight.game.advanceTicks(3); // one move interval: a second step

    EXPECT_EQ(fight.game.snapshot().playerPosition, (Position{3, 1}));
}

TEST(CombatFlow, AMonsterThatStaysUnawareDoesNotKeepCombatGoing)
{
    StagedFight fight = makeStagedFight({
        "##########",
        "#@g....#o#",
        "#......#.#",
        "#>.......#",
        "##########",
    }, StagedMonster{"goblin", 'g'}.json() + ", " + StagedMonster{"orc", 'o'}.json());
    startCombatWithPlayerFirst(fight);
    ASSERT_FALSE(findMonster(fight.game.snapshot(), "orc")->aware);

    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    ASSERT_NE(findMonster(snapshot, "orc"), nullptr);
    EXPECT_FALSE(findMonster(snapshot, "orc")->aware);
}

TEST(CombatFlow, CombatGoesOnWhileAnotherAwareMonsterLives)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#...o.#",
        "#>....#",
        "#######",
    }, StagedMonster{"goblin", 'g'}.json() + ", " + StagedMonster{"orc", 'o'}.json());
    startCombatWithPlayerFirst(fight, 2);

    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{}); // the goblin (lower id) dies

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Combat);
    ASSERT_TRUE(snapshot.combat.has_value());
    ASSERT_EQ(snapshot.combat->order.size(), 2u);
    for (const InitiativeView& entry : snapshot.combat->order) {
        EXPECT_NE(entry.name, "goblin");
    }
}

TEST(CombatFlow, AMonsterThatSpotsYouMidFightJoinsTheInitiativeOrder)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.detectionRadius = 20;
    StagedMonster orc{"orc", 'o'};
    orc.detectionRadius = 3;
    StagedFight fight = makeStagedFight({
        "################",
        "#@............g#",
        "#..............#",
        "#####.##########",
        "#>...o.........#",
        "################",
    }, goblin.json() + ", " + orc.json());
    startCombatWithPlayerFirst(fight);
    ASSERT_EQ(fight.game.snapshot().combat->order.size(), 2u);

    fight.dice.forceD20(10); // the orc's initiative
    // To (5, 2), above the gap in the wall: the orc, 2 squares below the gap, sees you.
    walkSteps(fight.game, {{1, 0}, {1, 0}, {1, 0}, {1, 0}, {0, 1}});

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_TRUE(snapshot.combat.has_value());
    EXPECT_EQ(snapshot.combat->order.size(), 3u);
    EXPECT_TRUE(findMonster(snapshot, "orc")->aware);
    EXPECT_THAT(fight.game.messages(), Contains("The orc spots you."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(CombatFlow, AtZeroHitPointsYouDie)
{
    StagedMonster ogre{"ogre", 'O'};
    ogre.damage = "2d8+4";
    StagedFight fight = makeStagedFight({
        "#######",
        "#@O...#",
        "#>....#",
        "#######",
    }, ogre.json());
    startCombatWithPlayerFirst(fight); // 20 HP

    fight.dice.forceD20(20);   // critical: 4d8 + 4
    fight.dice.forceDie(8, 8);
    fight.dice.forceDie(8, 8);
    fight.dice.forceDie(8, 1);
    fight.dice.forceDie(8, 1);
    fight.game.submit(EndTurnCommand{});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Dead);
    EXPECT_EQ(snapshot.stats.hp, 0);
    EXPECT_EQ(snapshot.killer, "ogre");
    EXPECT_FALSE(snapshot.combat.has_value());
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("You die.")));
}

TEST(CombatFlow, DeathIsPermanent)
{
    StagedMonster ogre{"ogre", 'O'};
    ogre.damage = "10d10+30";
    StagedFight fight = makeStagedFight({
        "#######",
        "#@O...#",
        "#>....#",
        "#######",
    }, ogre.json());
    startCombatWithPlayerFirst(fight);
    fight.dice.forceD20(19);
    fight.game.submit(EndTurnCommand{});
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Dead);
    const std::size_t lines = fight.game.messages().size();
    const std::uint64_t tick = fight.game.snapshot().tick;

    fight.game.submit(MoveCommand{Direction::South});
    fight.game.submit(AttackCommand{});
    fight.game.submit(EndTurnCommand{});
    fight.game.submit(DescendCommand{});
    fight.game.advanceTicks(20);

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Dead);
    EXPECT_EQ(snapshot.playerPosition, (Position{1, 1}));
    EXPECT_EQ(snapshot.tick, tick);
    EXPECT_EQ(fight.game.messages().size(), lines);
}

} // namespace
} // namespace dungeon::test
