// When the player dies, the snapshot carries the finished run's summary: the record the
// graveyard keeps (deepest floor, level, class, race, killer, gold, seed).

#include "Support/CombatTestSupport.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

const std::vector<std::string> ogreRoom{
    "#######",
    "#@O...#",
    "#>....#",
    "#######",
};

StagedMonster deadlyOgre()
{
    StagedMonster ogre{"ogre", 'O'};
    ogre.damage = "10d10+30";
    return ogre;
}

PlayerCharacter namedHero()
{
    PlayerCharacter hero = testHero();
    hero.className = "Fighter";
    hero.raceName = "Dwarf";
    hero.level = 3;
    return hero;
}

// The ogre hits (19 + its bonus beats AC 16) for far more than 20 HP.
void letTheOgreKillYou(StagedFight& fight)
{
    fight.dice.forceD20(19);
    fight.game.submit(EndTurnCommand{});
}

TEST(FinishedRun, ARunInProgressHasNoSummary)
{
    StagedFight fight = makeStagedFight(ogreRoom, deadlyOgre().json());
    startCombatWithPlayerFirst(fight);

    EXPECT_FALSE(fight.game.snapshot().finishedRun.has_value());
}

TEST(FinishedRun, OnDeathTheSnapshotSummarisesTheRun)
{
    StagedFight fight = makeStagedFight(ogreRoom, deadlyOgre().json());
    fight.game.placeGold({1, 1}, 37);
    fight.game.submit(PickUpCommand{});
    startCombatWithPlayerFirst(fight);
    fight.game.setPlayerCharacter(namedHero());

    letTheOgreKillYou(fight);

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_EQ(snapshot.mode, GameMode::Dead);
    ASSERT_TRUE(snapshot.finishedRun.has_value());
    const RunRecord& run = *snapshot.finishedRun;
    EXPECT_EQ(run.deepestFloor, 1);
    EXPECT_EQ(run.level, 3);
    EXPECT_EQ(run.className, "Fighter");
    EXPECT_EQ(run.raceName, "Dwarf");
    EXPECT_EQ(run.killer, "ogre");
    EXPECT_EQ(run.gold, 37);
}

TEST(FinishedRun, TheDeepestFloorIsTheOneThePlayerDiedOn)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@....#",
        "#>....#",
        "#######",
    }, deadlyOgre().json()); // every floor is this map, with no monster until one is placed
    fight.game.setPlayerCharacter(namedHero());
    fight.game.submit(MoveCommand{Direction::South});
    fight.game.submit(StopMovingCommand{});
    fight.game.submit(DescendCommand{}); // back on the start square, one floor deeper
    ASSERT_EQ(fight.game.snapshot().stats.depth, 2);

    fight.game.placeMonster("ogre", {2, 1});
    fight.dice.forceD20(20); // initiative: you first
    fight.dice.forceD20(1);
    fight.game.advanceTicks(1);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);
    letTheOgreKillYou(fight);

    ASSERT_TRUE(fight.game.snapshot().finishedRun.has_value());
    EXPECT_EQ(fight.game.snapshot().finishedRun->deepestFloor, 2);
}

TEST(FinishedRun, TheSummaryCarriesTheRunSeed)
{
    StagedMonster ogre = deadlyOgre();
    ogre.toHit = 100; // only a natural 1 misses
    StagedOptions options;
    options.seed = 4242;
    Game game = makeStagedGame(ogreRoom, ogre.json(), options); // a seeded run, dice not forced
    for (int turn = 0; turn < 20 && game.snapshot().mode != GameMode::Dead; ++turn) {
        game.advanceTicks(1);
        game.submit(EndTurnCommand{});
    }
    ASSERT_EQ(game.snapshot().mode, GameMode::Dead);

    ASSERT_TRUE(game.snapshot().finishedRun.has_value());
    EXPECT_EQ(game.snapshot().finishedRun->seed, 4242u);
    EXPECT_EQ(game.snapshot().finishedRun->seed, game.snapshot().seed);
}

} // namespace
} // namespace dungeon::test
