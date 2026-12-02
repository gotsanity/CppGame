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

} // namespace
} // namespace dungeon::test
