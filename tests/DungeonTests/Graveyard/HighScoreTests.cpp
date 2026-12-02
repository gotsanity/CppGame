// High scores: the graveyard's runs ranked deepest floor first, then level, then gold.

#include "Graveyard/Graveyard.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

RunRecord run(std::string killer, int floor, int level, int gold)
{
    return RunRecord{floor, level, "Fighter", "Human", std::move(killer), gold, 1ull};
}

std::vector<std::string> killersInOrder(const std::vector<RunRecord>& records)
{
    std::vector<std::string> killers;
    for (const RunRecord& record : records) {
        killers.push_back(record.killer);
    }
    return killers;
}

TEST(HighScores, DeeperRunsRankFirst)
{
    const std::vector<RunRecord> ranked = rankHighScores({run("rat", 2, 9, 900), run("ogre", 7, 1, 0), run("orc", 4, 3, 10)});

    EXPECT_EQ(killersInOrder(ranked), (std::vector<std::string>{"ogre", "orc", "rat"}));
}

TEST(HighScores, OnTheSameFloorTheHigherLevelRanksFirst)
{
    const std::vector<RunRecord> ranked = rankHighScores({run("rat", 5, 2, 999), run("ogre", 5, 4, 0)});

    EXPECT_EQ(killersInOrder(ranked), (std::vector<std::string>{"ogre", "rat"}));
}

TEST(HighScores, OnTheSameFloorAndLevelMoreGoldRanksFirst)
{
    const std::vector<RunRecord> ranked = rankHighScores({run("rat", 5, 4, 10), run("ogre", 5, 4, 300)});

    EXPECT_EQ(killersInOrder(ranked), (std::vector<std::string>{"ogre", "rat"}));
}

TEST(HighScores, ExactTiesKeepTheOrderTheRunsWereRecorded)
{
    const std::vector<RunRecord> ranked =
        rankHighScores({run("first", 3, 2, 5), run("second", 3, 2, 5), run("third", 3, 2, 5)});

    EXPECT_EQ(killersInOrder(ranked), (std::vector<std::string>{"first", "second", "third"}));
}

} // namespace
} // namespace dungeon::test
