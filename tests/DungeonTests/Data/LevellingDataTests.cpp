// levelling.json (the 5e XP tables) and config.json's "levelling" section: what loads, what is
// rejected, and that the shipped data follows 5e.

#include "Support/TestData.h"
#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::HasSubstr;

const std::string config = R"({
    "ticksPerSecond": 20, "moveIntervalMs": 150, "chordWindowMs": 60,
    "monsterWanderIntervalMs": { "min": 500, "max": 1000 } )";

const std::string goblin = R"({ "monsters": [ { "id": "goblin", "name": "Goblin", "glyph": "g", "cr": "1/4",
    "stats": { "hitPoints": 7, "armourClass": 15, "speed": 30,
        "abilities": { "str": 8, "dex": 14, "con": 10, "int": 10, "wis": 8, "cha": 8 } },
    "attack": { "name": "Scimitar", "toHit": 4, "damage": "1d6+2" }, "detectionRadius": 6 } ] })";

ContentSet load(const std::string& levelling, const std::string& configSections = {})
{
    return loadContent(ContentFiles{
        {"config.json", config + (configSections.empty() ? "" : ", " + configSections) + "}"},
        {"monsters.json", goblin},
        {"levelling.json", levelling},
    });
}

ContentError loadExpectingError(const std::string& levelling, const std::string& configSections = {})
{
    try {
        load(levelling, configSections);
    }
    catch (const ContentError& error) {
        return error;
    }
    ADD_FAILURE() << "expected ContentError";
    return ContentError{"", "", ""};
}

const std::string small = R"({ "experienceThresholds": [0, 300, 900],
    "experienceByChallengeRating": { "1/4": 50 }, "abilityScoreImprovementLevels": [3] })";

TEST(LevellingData, TheTablesLoad)
{
    const LevellingTable table = load(small).levelling;

    EXPECT_EQ(table.topLevel(), 3);
    EXPECT_EQ(table.experienceFor(ChallengeRating{2}), 50);
    EXPECT_EQ(table.abilityScoreImprovementLevels, std::vector<int>{3});
}

TEST(LevellingData, EveryMonstersChallengeRatingNeedsAnXpValue)
{
    const ContentError error = loadExpectingError(R"({ "experienceThresholds": [0, 300],
        "experienceByChallengeRating": { "1": 200 }, "abilityScoreImprovementLevels": [] })");

    EXPECT_EQ(error.file(), "levelling.json");
    EXPECT_THAT(error.what(), HasSubstr("CR 1/4"));
    EXPECT_THAT(error.what(), HasSubstr("goblin"));
}

TEST(LevellingData, ThresholdsMustStartAtZeroAndRise)
{
    EXPECT_THAT(loadExpectingError(R"({ "experienceThresholds": [100, 300],
        "experienceByChallengeRating": { "1/4": 50 }, "abilityScoreImprovementLevels": [] })").what(),
        HasSubstr("must start at 0"));
    EXPECT_EQ(loadExpectingError(R"({ "experienceThresholds": [0, 300, 300],
        "experienceByChallengeRating": { "1/4": 50 }, "abilityScoreImprovementLevels": [] })").field(),
        "experienceThresholds[2]");
}

TEST(LevellingData, UnknownChallengeRatingsAndBadAsiLevelsAreRejected)
{
    EXPECT_EQ(loadExpectingError(R"({ "experienceThresholds": [0, 300],
        "experienceByChallengeRating": { "1/4": 50, "1/3": 70 }, "abilityScoreImprovementLevels": [] })").field(),
        "experienceByChallengeRating.1/3");
    EXPECT_EQ(loadExpectingError(R"({ "experienceThresholds": [0, 300],
        "experienceByChallengeRating": { "1/4": 50 }, "abilityScoreImprovementLevels": [3] })").field(),
        "abilityScoreImprovementLevels[0]");
}

TEST(LevellingData, TheLevellingConfigLoadsAndIsValidated)
{
    const LevellingSettings settings = load(small, R"("levelling": { "hitPoints": "roll", "abilityScoreMaximum": 22,
        "pastTable": { "experiencePerLevel": 1000, "hitPointsPerLevel": 0, "abilityIncreaseEveryLevels": 4 } })")
                                           .settings.levelling;
    EXPECT_EQ(settings.hitPoints, HitPointGain::Roll);
    EXPECT_EQ(settings.abilityScoreMaximum, 22);
    EXPECT_EQ(settings.pastTable.experiencePerLevel, 1000);
    EXPECT_EQ(settings.pastTable.hitPointsPerLevel, 0);
    EXPECT_EQ(settings.pastTable.abilityIncreaseEveryLevels, 4);

    EXPECT_EQ(loadExpectingError(small, R"("levelling": { "hitPoints": "max" })").field(), "levelling.hitPoints");
    EXPECT_EQ(loadExpectingError(small, R"("levelling": { "pastTable": { "experiencePerLevel": 0 } })").field(),
        "levelling.pastTable.experiencePerLevel");
    EXPECT_EQ(loadExpectingError(small, R"("levelling": { "pastTable": { "hitPointsPerLevel": -1 } })").field(),
        "levelling.pastTable.hitPointsPerLevel");
    EXPECT_EQ(
        loadExpectingError(small, R"("levelling": { "pastTable": { "abilityIncreaseEveryLevels": 0 } })").field(),
        "levelling.pastTable.abilityIncreaseEveryLevels");
}

TEST(LevellingData, TheShippedTablesFollow5e)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());
    const LevellingTable& table = content.levelling;

    ASSERT_EQ(table.topLevel(), 20);
    EXPECT_EQ(table.experienceThresholds[1], 300);     // level 2
    EXPECT_EQ(table.experienceThresholds[4], 6500);    // level 5
    EXPECT_EQ(table.experienceThresholds[10], 85000);  // level 11
    EXPECT_EQ(table.experienceThresholds[19], 355000); // level 20
    EXPECT_EQ(table.experienceFor(ChallengeRating{0}), 10);
    EXPECT_EQ(table.experienceFor(ChallengeRating{1}), 25);
    EXPECT_EQ(table.experienceFor(ChallengeRating{4}), 100);
    EXPECT_EQ(table.experienceFor(ChallengeRating{8 * 5}), 1800);
    EXPECT_EQ(table.experienceFor(ChallengeRating{8 * 30}), 155000);
    EXPECT_EQ(table.abilityScoreImprovementLevels, (std::vector<int>{4, 8, 12, 16, 19}));
    EXPECT_EQ(content.settings.levelling.hitPoints, HitPointGain::Average);
    EXPECT_EQ(content.settings.levelling.abilityScoreMaximum, 20);
}

} // namespace
} // namespace dungeon::test
