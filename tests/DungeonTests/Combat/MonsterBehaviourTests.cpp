// Monster AI archetypes: a Brute charges, a Skirmisher keeps its distance and attacks at range,
// a Caster stays behind the others and casts; any of them may be cowardly and flee at low HP.

#include "Support/CombatTestSupport.h"

#include "World/LineOfSight.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;
using ::testing::Not;

// Skirmishers and casters back off to 4 squares; cowards flee below 30% of their HP.
const std::string aiConfig = R"("monsterAi": { "keepDistance": 4, "fleeBelowPercent": 30 })";

const MonsterView& monsterNamed(const Snapshot& snapshot, const std::string& name)
{
    for (const MonsterView& monster : snapshot.monsters) {
        if (monster.name == name) {
            return monster;
        }
    }
    throw std::invalid_argument{"no monster named " + name};
}

int distanceToPlayer(const Game& game, const std::string& name)
{
    const Snapshot snapshot = game.snapshot();
    return gridDistance(monsterNamed(snapshot, name).position, snapshot.playerPosition);
}

bool logMentions(const Game& game, const std::string& text)
{
    for (const std::string& line : game.messages()) {
        if (line.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

StagedMonster archer()
{
    StagedMonster monster{"archer", 'a'};
    monster.ai = "skirmisher";
    monster.detectionRadius = 20;
    monster.rangedAttack = rangedJson("Shortbow", 4, "1d6+2", 80); // 16 squares
    return monster;
}

TEST(MonsterBehaviour, ASkirmisherNextToYouBacksOffToItsDistanceAndShoots)
{
    StagedFight fight = makeStagedFight({
        "################",
        "#@a............#",
        "#>.............#",
        "################",
    }, archer().json(), StagedOptions{.extraConfig = aiConfig});
    startCombatWithPlayerFirst(fight);

    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(distanceToPlayer(fight.game, "archer"), 4);
    EXPECT_TRUE(logMentions(fight.game, "The archer attacks you with Shortbow"));
}

TEST(MonsterBehaviour, ASkirmisherInRangeShootsWithoutClosingIn)
{
    StagedFight fight = makeStagedFight({
        "################",
        "#@.........a...#",
        "#>.............#",
        "################",
    }, archer().json(), StagedOptions{.extraConfig = aiConfig});
    startCombatWithPlayerFirst(fight);

    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(distanceToPlayer(fight.game, "archer"), 10);
    EXPECT_TRUE(logMentions(fight.game, "The archer attacks you with Shortbow"));
}

TEST(MonsterBehaviour, ASkirmisherOutOfRangeClosesInUntilItCanShoot)
{
    StagedMonster shortRange = archer();
    shortRange.rangedAttack = rangedJson("Sling", 4, "1d4+2", 30); // 6 squares
    StagedFight fight = makeStagedFight({
        "################",
        "#@...........a.#",
        "#>.............#",
        "################",
    }, shortRange.json(), StagedOptions{.extraConfig = aiConfig});
    startCombatWithPlayerFirst(fight);

    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(distanceToPlayer(fight.game, "archer"), 6);
    EXPECT_TRUE(logMentions(fight.game, "The archer attacks you with Sling"));
}

// A cowardly 10 HP goblin next to you; it flees below 3 HP (30%).
StagedFight cowardNextToYou(int detectionRadius = 20)
{
    StagedMonster coward{"coward", 'c'};
    coward.cowardly = true;
    coward.hitPoints = 10;
    coward.detectionRadius = detectionRadius;
    StagedFight fight = makeStagedFight({
        "####################",
        "#@c................#",
        "#>.................#",
        "####################",
    }, coward.json(), StagedOptions{.extraConfig = aiConfig});
    startCombatWithPlayerFirst(fight);
    return fight;
}

// You hit it (15 + 5 vs AC 12) for d8 + 3.
void hitFor(StagedFight& fight, int d8)
{
    fight.dice.forceD20(15);
    fight.dice.forceDie(8, d8);
    fight.game.submit(AttackCommand{});
}

TEST(MonsterBehaviour, ACowardlyMonsterBelowTheThresholdRunsInsteadOfAttacking)
{
    StagedFight fight = cowardNextToYou();
    hitFor(fight, 5); // 8 damage: 2 HP left, below 30%

    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(distanceToPlayer(fight.game, "coward"), 7);
    EXPECT_TRUE(logMentions(fight.game, "The coward flees!"));
    EXPECT_FALSE(logMentions(fight.game, "The coward attacks you"));
    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Combat);
}

TEST(MonsterBehaviour, ACowardlyMonsterAboveTheThresholdKeepsFighting)
{
    StagedFight fight = cowardNextToYou();
    hitFor(fight, 4); // 7 damage: 3 HP left, exactly 30%

    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(distanceToPlayer(fight.game, "coward"), 1);
    EXPECT_TRUE(logMentions(fight.game, "The coward attacks you"));
    EXPECT_FALSE(logMentions(fight.game, "flees"));
}

TEST(MonsterBehaviour, AFleeingMonsterThatGetsOutOfSightEscapesAndTheFightCanEnd)
{
    StagedFight fight = cowardNextToYou(3);
    hitFor(fight, 5);

    fight.game.submit(EndTurnCommand{});

    EXPECT_TRUE(logMentions(fight.game, "The coward escapes."));
    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    EXPECT_FALSE(monsterNamed(snapshot, "coward").aware);
}

TEST(MonsterBehaviour, ACorneredCowardFights)
{
    StagedMonster coward{"coward", 'c'};
    coward.cowardly = true;
    coward.hitPoints = 10;
    StagedFight fight = makeStagedFight({
        "#####",
        "#@c##",
        "#>###",
        "#####",
    }, coward.json(), StagedOptions{.extraConfig = aiConfig});
    startCombatWithPlayerFirst(fight);
    hitFor(fight, 5);

    fight.game.submit(EndTurnCommand{});

    EXPECT_TRUE(logMentions(fight.game, "The coward attacks you"));
}

TEST(MonsterBehaviour, ACasterStaysBehindItsAlliesAndCasts)
{
    StagedMonster brute{"brute", 'b'};
    brute.detectionRadius = 20;
    brute.speed = 5; // one square a turn: it stays well out in front
    StagedMonster caster{"caster", 'm'};
    caster.ai = "caster";
    caster.detectionRadius = 20;
    caster.spell = rangedJson("Spiritual Weapon", 4, "1d8+2", 60); // 12 squares
    StagedFight fight = makeStagedFight({
        "##################",
        "#@.....m.b.......#",
        "#>...............#",
        "##################",
    }, brute.json() + ", " + caster.json(), StagedOptions{.extraConfig = aiConfig});
    startCombatWithPlayerFirst(fight, 2);

    fight.game.submit(EndTurnCommand{});

    EXPECT_GT(distanceToPlayer(fight.game, "caster"), distanceToPlayer(fight.game, "brute"));
    EXPECT_TRUE(logMentions(fight.game, "The caster casts Spiritual Weapon at you"));
}

TEST(MonsterBehaviour, ABruteChargesIntoMelee)
{
    StagedMonster brute{"brute", 'b'};
    brute.ai = "brute";
    brute.detectionRadius = 20;
    StagedFight fight = makeStagedFight({
        "##############",
        "#@.....b.....#",
        "#>...........#",
        "##############",
    }, brute.json(), StagedOptions{.extraConfig = aiConfig});
    startCombatWithPlayerFirst(fight);

    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(distanceToPlayer(fight.game, "brute"), 1);
    EXPECT_TRUE(logMentions(fight.game, "The brute attacks you:"));
}

TEST(MonsterBehaviour, ABruteThatCannotReachYouThrowsItsRangedAttack)
{
    StagedMonster brute{"orc", 'o'};
    brute.detectionRadius = 20;
    brute.rangedAttack = rangedJson("Javelin", 5, "1d6+3", 30); // 6 squares
    StagedFight fight = makeStagedFight({
        "####################",
        "#@...........o.....#",
        "#>.................#",
        "####################",
    }, brute.json(), StagedOptions{.extraConfig = aiConfig});
    startCombatWithPlayerFirst(fight);

    fight.game.submit(EndTurnCommand{});

    EXPECT_EQ(distanceToPlayer(fight.game, "orc"), 6);
    EXPECT_TRUE(logMentions(fight.game, "The orc attacks you with Javelin"));
}

} // namespace
} // namespace dungeon::test
