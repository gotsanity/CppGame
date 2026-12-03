// A run is appended to the graveyard exactly once, when it ends in death. The executable shows
// every frame's snapshot to a GraveyardRecorder; these tests do the same with a temp file.

#include "Graveyard/GraveyardRecorder.h"

#include "Graveyard/Graveyard.h"
#include "Support/CombatTestSupport.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace dungeon::test {
namespace {

class GraveyardRecording : public ::testing::Test {
protected:
    void SetUp() override
    {
        const ::testing::TestInfo* info = ::testing::UnitTest::GetInstance()->current_test_info();
        path_ = std::filesystem::temp_directory_path()
            / (std::string{"dungeon-graveyard-recorder-"} + info->name() + ".jsonl");
        std::filesystem::remove(path_);
    }
    void TearDown() override { std::filesystem::remove(path_); }

    std::filesystem::path path_;
};

StagedFight ogreFight()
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
    return fight;
}

void die(StagedFight& fight)
{
    fight.dice.forceD20(19);
    fight.game.submit(EndTurnCommand{});
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Dead);
}

TEST_F(GraveyardRecording, NothingIsRecordedWhileTheRunGoesOn)
{
    StagedFight fight = ogreFight();
    GraveyardRecorder recorder{path_};

    EXPECT_FALSE(recorder.recordIfFinished(fight.game.snapshot()));
    EXPECT_FALSE(std::filesystem::exists(path_));
}

TEST_F(GraveyardRecording, DeathAppendsTheRunOnceHoweverOftenItIsSeen)
{
    StagedFight fight = ogreFight();
    GraveyardRecorder recorder{path_};
    recorder.recordIfFinished(fight.game.snapshot());
    die(fight);

    EXPECT_TRUE(recorder.recordIfFinished(fight.game.snapshot()));
    EXPECT_FALSE(recorder.recordIfFinished(fight.game.snapshot()));
    fight.game.advanceTicks(5);
    EXPECT_FALSE(recorder.recordIfFinished(fight.game.snapshot()));

    const GraveyardContents contents = readGraveyard(path_);
    ASSERT_EQ(contents.records.size(), 1u);
    EXPECT_EQ(contents.records[0], *fight.game.snapshot().finishedRun);
    EXPECT_EQ(contents.records[0].killer, "ogre");
}

TEST_F(GraveyardRecording, EachRunIsAddedToTheRunsBeforeIt)
{
    for (int run = 0; run < 2; ++run) {
        StagedFight fight = ogreFight();
        GraveyardRecorder recorder{path_}; // one recorder per run
        die(fight);
        recorder.recordIfFinished(fight.game.snapshot());
    }

    EXPECT_EQ(readGraveyard(path_).records.size(), 2u);
}

} // namespace
} // namespace dungeon::test
