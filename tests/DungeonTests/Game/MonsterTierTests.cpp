// Depth makes monsters harder: only CR tiers up to depth / 2 (at least 1/8) spawn, and every N
// floors monsters get a stat boost (HP, to-hit, AC), all tunable in config.json.

#include "Support/CombatTestSupport.h"
#include "Support/Stairs.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;
using ::testing::IsSubsetOf;

// One big room with the stair next to the start, so descending is one step.
const std::vector<std::string> bigRoom = {
    "##############################",
    "#@>..........................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "#............................#",
    "##############################",
};

StagedMonster tiered(const std::string& id, char glyph, const std::string& cr)
{
    StagedMonster monster{id, glyph};
    monster.cr = cr;
    monster.detectionRadius = 0; // never notices you: no fights while descending
    return monster;
}

const std::string tieredRoster = tiered("rat", 'r', "1/8").json() + ", " + tiered("orc", 'o', "1/2").json() + ", "
    + tiered("spider", 's', "1").json() + ", " + tiered("ogre", 'O', "2").json();

std::set<std::string> namesOnFloor(const Game& game)
{
    std::set<std::string> names;
    for (const MonsterView& monster : game.snapshot().monsters) {
        names.insert(monster.name);
    }
    return names;
}

// The monster names seen on depths 1..maxDepth, per depth, over a few seeds.
std::vector<std::set<std::string>> namesByDepth(int maxDepth)
{
    std::vector<std::set<std::string>> byDepth(static_cast<std::size_t>(maxDepth) + 1);
    for (std::uint64_t seed = 1; seed <= 5; ++seed) {
        Game game = makeStagedGame(bigRoom, tieredRoster, StagedOptions{StagedLayout::OneRoom, 20, seed});
        for (int depth = 1; depth <= maxDepth; ++depth) {
            if (depth > 1) {
                descendOnce(game);
            }
            const std::set<std::string> names = namesOnFloor(game);
            byDepth[static_cast<std::size_t>(depth)].insert(names.begin(), names.end());
        }
    }
    return byDepth;
}

TEST(MonsterTiers, OnlyMonstersWithCrUpToHalfTheDepthSpawn)
{
    const std::vector<std::set<std::string>> byDepth = namesByDepth(4);

    EXPECT_THAT(byDepth[1], IsSubsetOf(std::set<std::string>{"rat", "orc"}));  // CR <= 1/2
    EXPECT_THAT(byDepth[2], IsSubsetOf(std::set<std::string>{"rat", "orc", "spider"})); // CR <= 1
    EXPECT_THAT(byDepth[3], IsSubsetOf(std::set<std::string>{"rat", "orc", "spider"})); // CR <= 1 1/2
}

TEST(MonsterTiers, DeeperFloorsSpawnHigherTiers)
{
    const std::vector<std::set<std::string>> byDepth = namesByDepth(4);

    EXPECT_THAT(byDepth[2], Contains("spider"));
    EXPECT_THAT(byDepth[4], Contains("ogre")); // CR 2 at depth 4
}

TEST(MonsterTiers, TheLowestTierIsCrOneEighthEvenWhereDepthOverTwoIsLess)
{
    // With 16 depths per CR, depth 1 allows CR 1/16: rounded up to the 1/8 minimum.
    const std::string config = R"("monsterScaling": { "depthsPerChallengeRating": 16, "boostEveryFloors": 3,
        "hitPointsPerBoost": 5, "toHitPerBoost": 1, "armourClassPerBoost": 1 })";
    const std::string roster = tiered("rat", 'r', "1/8").json() + ", " + tiered("goblin", 'g', "1/4").json();

    const Game game = makeStagedGame(bigRoom, roster, StagedOptions{StagedLayout::OneRoom, 20, 7, config});

    EXPECT_EQ(namesOnFloor(game), (std::set<std::string>{"rat"}));
}

TEST(MonsterTiers, TheSameSeedSpawnsTheSameMonstersOnEveryFloor)
{
    const auto floors = [](std::uint64_t seed) {
        Game game = makeStagedGame(bigRoom, tieredRoster, StagedOptions{StagedLayout::OneRoom, 20, seed});
        std::vector<std::pair<std::string, Position>> seen;
        for (int depth = 1; depth <= 4; ++depth) {
            if (depth > 1) {
                descendOnce(game);
            }
            for (const MonsterView& monster : game.snapshot().monsters) {
                seen.emplace_back(monster.name, monster.position);
            }
        }
        return seen;
    };

    EXPECT_EQ(floors(11), floors(11));
}

// Boost every 2 floors: +5 HP, +1 to hit, +1 AC.
const std::string boostConfig = R"("monsterScaling": { "depthsPerChallengeRating": 2, "boostEveryFloors": 2,
    "hitPointsPerBoost": 5, "toHitPerBoost": 1, "armourClassPerBoost": 1 })";

StagedMonster boostedGoblin()
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.hitPoints = 10;
    goblin.armourClass = 12;
    goblin.toHit = 4;
    goblin.detectionRadius = 1;
    return goblin;
}

TEST(MonsterScaling, MonstersOnTheFirstFloorsHaveTheirStatBlockHitPoints)
{
    Game game = makeStagedGame(bigRoom, boostedGoblin().json(),
        StagedOptions{StagedLayout::OneRoom, 1, 42, boostConfig});
    EXPECT_EQ(game.snapshot().monsters.at(0).hitPoints, 10);

    descendOnce(game); // depth 2: still no boost
    EXPECT_EQ(game.snapshot().monsters.at(0).hitPoints, 10);
}

TEST(MonsterScaling, EveryNFloorsMonstersGainHitPoints)
{
    Game game = makeStagedGame(bigRoom, boostedGoblin().json(),
        StagedOptions{StagedLayout::OneRoom, 1, 42, boostConfig});

    descendOnce(game);
    descendOnce(game); // depth 3: one boost
    EXPECT_EQ(game.snapshot().monsters.at(0).hitPoints, 15);

    descendOnce(game);
    descendOnce(game); // depth 5: two boosts
    EXPECT_EQ(game.snapshot().monsters.at(0).hitPoints, 20);
}

TEST(MonsterScaling, BoostedMonstersAreHarderToHitAndHitHarder)
{
    StagedFight fight = makeStagedFight(bigRoom, boostedGoblin().json(), StagedOptions{.extraConfig = boostConfig});
    descendOnce(fight.game);
    descendOnce(fight.game); // depth 3: AC 13, +5 to hit
    fight.game.placeMonster("goblin", {1, 2});
    startCombatWithPlayerFirst(fight);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);

    fight.dice.forceD20(8); // your attack
    fight.dice.forceDie(8, 1);
    // its attack (next turn, after yours)
    fight.game.submit(AttackCommand{});
    fight.dice.forceD20(10);
    fight.game.submit(EndTurnCommand{});

    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("You attack the goblin: 8 + 5 = 13 vs AC 13")));
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("The goblin attacks you: 10 + 5 = 15 vs AC 16")));
}

} // namespace
} // namespace dungeon::test
