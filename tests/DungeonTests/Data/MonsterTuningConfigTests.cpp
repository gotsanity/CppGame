// The optional "monsterAi" and "monsterScaling" sections of config.json.

#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::HasSubstr;

const std::string timing = R"(
    "ticksPerSecond": 20,
    "moveIntervalMs": 150,
    "chordWindowMs": 60,
    "monsterWanderIntervalMs": { "min": 500, "max": 1000 })";

Settings loadSettings(const std::string& sections)
{
    return loadContent(ContentFiles{{"config.json", "{" + timing + ", " + sections + "}"}}).settings;
}

ContentError loadExpectingError(const std::string& sections)
{
    try {
        loadSettings(sections);
    }
    catch (const ContentError& error) {
        return error;
    }
    ADD_FAILURE() << "expected ContentError";
    return ContentError{"", "", ""};
}

const std::string scaling = R"("monsterScaling": { "depthsPerChallengeRating": 3, "boostEveryFloors": 4,
    "hitPointsPerBoost": 6, "toHitPerBoost": 2, "armourClassPerBoost": 0 })";

TEST(MonsterTuningConfig, AiTuningComesFromConfig)
{
    const Settings settings = loadSettings(R"("monsterAi": { "keepDistance": 5, "fleeBelowPercent": 40 })");

    EXPECT_EQ(settings.monsterAi.keepDistance, 5);
    EXPECT_EQ(settings.monsterAi.fleeBelowPercent, 40);
}

TEST(MonsterTuningConfig, DepthScalingComesFromConfig)
{
    const MonsterScalingSettings settings = loadSettings(scaling).monsterScaling;

    EXPECT_EQ(settings.depthsPerChallengeRating, 3);
    EXPECT_EQ(settings.boostEveryFloors, 4);
    EXPECT_EQ(settings.hitPointsPerBoost, 6);
    EXPECT_EQ(settings.toHitPerBoost, 2);
    EXPECT_EQ(settings.armourClassPerBoost, 0);
}

TEST(MonsterTuningConfig, TheShippedConfigFollowsTheSpecTierRule)
{
    const Settings settings = loadContentDirectory(shippedGameDataDirectory()).settings;

    EXPECT_EQ(settings.monsterScaling.depthsPerChallengeRating, 2); // CR <= depth / 2
    EXPECT_GE(settings.monsterScaling.boostEveryFloors, 1);
}

TEST(MonsterTuningConfig, AFleeThresholdOutside0To100IsRejected)
{
    const ContentError error = loadExpectingError(R"("monsterAi": { "keepDistance": 4, "fleeBelowPercent": 120 })");

    EXPECT_EQ(error.field(), "monsterAi.fleeBelowPercent");
}

TEST(MonsterTuningConfig, AKeepDistanceBelow1IsRejected)
{
    const ContentError error = loadExpectingError(R"("monsterAi": { "keepDistance": 0, "fleeBelowPercent": 25 })");

    EXPECT_EQ(error.field(), "monsterAi.keepDistance");
}

TEST(MonsterTuningConfig, BoostingEvery0FloorsIsRejected)
{
    const ContentError error = loadExpectingError(R"("monsterScaling": { "depthsPerChallengeRating": 2,
        "boostEveryFloors": 0, "hitPointsPerBoost": 5, "toHitPerBoost": 1, "armourClassPerBoost": 1 })");

    EXPECT_EQ(error.field(), "monsterScaling.boostEveryFloors");
}

TEST(MonsterTuningConfig, ANegativeBoostIsRejected)
{
    const ContentError error = loadExpectingError(R"("monsterScaling": { "depthsPerChallengeRating": 2,
        "boostEveryFloors": 3, "hitPointsPerBoost": -1, "toHitPerBoost": 1, "armourClassPerBoost": 1 })");

    EXPECT_EQ(error.field(), "monsterScaling.hitPointsPerBoost");
    EXPECT_THAT(error.what(), HasSubstr("negative"));
}

TEST(MonsterTuningConfig, AMissingScalingFieldIsNamed)
{
    const ContentError error = loadExpectingError(R"("monsterScaling": { "depthsPerChallengeRating": 2 })");

    EXPECT_EQ(error.field(), "monsterScaling.boostEveryFloors");
}

} // namespace
} // namespace dungeon::test
