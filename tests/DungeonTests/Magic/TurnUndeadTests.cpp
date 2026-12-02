// Channel Divinity: Turn Undead (spec story 79). Each undead within 30 ft that the cleric can see
// makes a WIS save against the spell save DC (13 for the fixture cleric); on a failure it is
// turned: it runs and won't attack. Other monsters ignore it.

#include "Support/SpellTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

// A skeleton (undead, WIS 10) next to you; it would attack you on its turn.
StagedMonster skeleton()
{
    StagedMonster monster{"skeleton", 's'};
    monster.type = "undead";
    monster.hitPoints = 13;
    return monster;
}

StagedMonster goblin()
{
    StagedMonster monster{"goblin", 'g'};
    return monster;
}

Position positionOf(const Snapshot& snapshot, const std::string& name)
{
    for (const MonsterView& monster : snapshot.monsters) {
        if (monster.name == name) {
            return monster.position;
        }
    }
    return {-1, -1};
}

int distance(Position a, Position b)
{
    return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
}

const std::vector<std::string> skeletonNextToYou{
    "############",
    "#@s........#",
    "#>.........#",
    "############",
};

TEST(TurnUndead, AnUndeadThatFailsItsSaveFleesAndDoesNotAttack)
{
    StagedFight fight = casterFight(skeletonNextToYou, skeleton().json());
    startFightPlayerFirst(fight);
    fight.dice.forceD20(12); // 12 + 0 vs DC 13
    fight.game.submit(TurnUndeadCommand{});

    EXPECT_TRUE(logHas(fight.game, "The skeleton makes a WIS save: 12 + 0 = 12 vs DC 13, failure."));
    EXPECT_TRUE(logHas(fight.game, "The skeleton is turned!"));
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "channel_divinity"), 0);

    const Position before = positionOf(fight.game.snapshot(), "skeleton");
    fight.game.submit(EndTurnCommand{});

    EXPECT_FALSE(logHas(fight.game, "The skeleton attacks you"));
    EXPECT_EQ(fight.game.snapshot().stats.hp, 10);
    const Snapshot after = fight.game.snapshot();
    const Position now = positionOf(after, "skeleton");
    const bool ranAway = distance(now, after.playerPosition) > distance(before, after.playerPosition);
    EXPECT_TRUE(ranAway) << "it should run from you";
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(TurnUndead, AnUndeadThatSavesKeepsFighting)
{
    StagedFight fight = casterFight(skeletonNextToYou, skeleton().json());
    startFightPlayerFirst(fight);
    fight.dice.forceD20(13);
    fight.game.submit(TurnUndeadCommand{});
    EXPECT_TRUE(logHas(fight.game, "The skeleton resists."));

    fight.dice.forceD20(2); // its attack misses
    fight.game.submit(EndTurnCommand{});
    EXPECT_TRUE(logHas(fight.game, "The skeleton attacks you"));
}

TEST(TurnUndead, DoesNothingToMonstersThatAreNotUndead)
{
    StagedFight fight = casterFight({
        "############",
        "#@g........#",
        "#>.........#",
        "############",
    }, goblin().json());
    startFightPlayerFirst(fight);
    fight.game.submit(TurnUndeadCommand{});

    EXPECT_TRUE(logHas(fight.game, "There are no undead within 30 feet."));
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "channel_divinity"), 1); // nothing spent
    ASSERT_TRUE(fight.game.snapshot().combat.has_value());
    EXPECT_TRUE(fight.game.snapshot().combat->actionAvailable);
}

TEST(TurnUndead, OnlyTheUndeadInAMixedGroupSave)
{
    StagedFight fight = casterFight({
        "############",
        "#@s........#",
        "#>g........#",
        "############",
    }, skeleton().json() + ", " + goblin().json());
    startFightPlayerFirst(fight, 2);
    fight.dice.forceD20(1); // only the skeleton rolls
    fight.game.submit(TurnUndeadCommand{});

    EXPECT_TRUE(logHas(fight.game, "The skeleton is turned!"));
    EXPECT_FALSE(logHas(fight.game, "The goblin makes a WIS save"));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(TurnUndead, NeedsChannelDivinityLeft)
{
    StagedFight fight = casterFight(skeletonNextToYou, skeleton().json());
    startFightPlayerFirst(fight);
    fight.dice.forceD20(20);
    fight.game.submit(TurnUndeadCommand{});
    fight.dice.forceD20(2);
    fight.game.submit(EndTurnCommand{});

    fight.game.submit(TurnUndeadCommand{});
    EXPECT_TRUE(logHas(fight.game, "You have no Channel Divinity left."));
}

TEST(TurnUndead, NeedsTheFeature)
{
    StagedFight fight = casterFight(skeletonNextToYou, skeleton().json(), "wizard");
    startFightPlayerFirst(fight);
    fight.game.submit(TurnUndeadCommand{});
    EXPECT_TRUE(logHas(fight.game, "You can't channel divinity."));
}

TEST(TurnUndead, DamageEndsTheTurning)
{
    StagedMonster sharpEyed = skeleton();
    sharpEyed.detectionRadius = 20; // it stays in sight (and in the fight) while it runs
    StagedFight fight = casterFight(skeletonNextToYou, sharpEyed.json());
    startFightPlayerFirst(fight);
    fight.dice.forceD20(1);
    fight.game.submit(TurnUndeadCommand{});
    fight.game.submit(EndTurnCommand{}); // it runs

    fight.dice.forceD20(1); // a failed save against Sacred Flame
    fight.dice.forceDie(8, 1);
    fight.game.submit(CastSpellCommand{"sacred_flame"});
    EXPECT_TRUE(logHas(fight.game, "The skeleton is no longer turned."));
}

} // namespace
} // namespace dungeon::test
