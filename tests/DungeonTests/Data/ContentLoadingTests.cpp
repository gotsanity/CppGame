#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace dungeon::test {
namespace {

using ::testing::HasSubstr;

TEST(ContentLoading, ConfigJsonDrivesTheTimingTunables)
{
    const Game game = makeGameFromConfigJson(R"({
        "tickRate": 10,
        "movementIntervalMs": 200,
        "chordWindowMs": 40,
        "monsterWanderIntervalMs": { "min": 300, "max": 900 }
    })");

    const Config& config = game.config();
    EXPECT_EQ(config.tickRate, 10);
    EXPECT_EQ(config.movementIntervalMs, 200);
    EXPECT_EQ(config.chordWindowMs, 40);
    EXPECT_EQ(config.monsterWanderIntervalMs.min, 300);
    EXPECT_EQ(config.monsterWanderIntervalMs.max, 900);
}

TEST(ContentLoading, MalformedJsonIsRejectedNamingTheFile)
{
    try {
        makeGameFromConfigJson(R"({ "tickRate": 20, )");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.file(), "config.json");
        EXPECT_THAT(error.what(), HasSubstr("config.json"));
        EXPECT_THAT(error.what(), HasSubstr("not valid JSON"));
    }
}

TEST(ContentLoading, AMissingRequiredFieldIsRejectedNamingFileAndField)
{
    try {
        makeGameFromConfigJson(R"({
            "tickRate": 20,
            "movementIntervalMs": 150,
            "monsterWanderIntervalMs": { "min": 500, "max": 1000 }
        })");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.file(), "config.json");
        EXPECT_EQ(error.field(), "chordWindowMs");
        EXPECT_THAT(error.what(), HasSubstr("config.json"));
        EXPECT_THAT(error.what(), HasSubstr("chordWindowMs"));
        EXPECT_THAT(error.what(), HasSubstr("missing"));
    }
}

TEST(ContentLoading, AMissingNestedFieldIsNamedByItsFullPath)
{
    try {
        makeGameFromConfigJson(R"({
            "tickRate": 20,
            "movementIntervalMs": 150,
            "chordWindowMs": 60,
            "monsterWanderIntervalMs": { "min": 500 }
        })");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.field(), "monsterWanderIntervalMs.max");
    }
}

TEST(ContentLoading, AFieldOfTheWrongTypeIsRejectedNamingFileAndField)
{
    try {
        makeGameFromConfigJson(R"({
            "tickRate": 20,
            "movementIntervalMs": "fast",
            "chordWindowMs": 60,
            "monsterWanderIntervalMs": { "min": 500, "max": 1000 }
        })");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.file(), "config.json");
        EXPECT_EQ(error.field(), "movementIntervalMs");
        EXPECT_THAT(error.what(), HasSubstr("expected an integer"));
        EXPECT_THAT(error.what(), HasSubstr("string"));
    }
}

TEST(ContentLoading, AFractionalNumberIsNotAnInteger)
{
    try {
        makeGameFromConfigJson(R"({
            "tickRate": 20.5,
            "movementIntervalMs": 150,
            "chordWindowMs": 60,
            "monsterWanderIntervalMs": { "min": 500, "max": 1000 }
        })");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.field(), "tickRate");
        EXPECT_THAT(error.what(), HasSubstr("expected an integer"));
    }
}

TEST(ContentLoading, ANestedFieldThatIsNotAnObjectIsRejected)
{
    try {
        makeGameFromConfigJson(R"({
            "tickRate": 20,
            "movementIntervalMs": 150,
            "chordWindowMs": 60,
            "monsterWanderIntervalMs": 750
        })");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.field(), "monsterWanderIntervalMs");
        EXPECT_THAT(error.what(), HasSubstr("expected an object"));
    }
}

TEST(ContentLoading, AFileWhoseTopLevelIsNotAnObjectIsRejected)
{
    try {
        makeGameFromConfigJson("[1, 2, 3]");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.file(), "config.json");
        EXPECT_THAT(error.what(), HasSubstr("expected an object"));
    }
}

TEST(ContentLoading, ANonPositiveTimingValueIsRejected)
{
    try {
        makeGameFromConfigJson(R"({
            "tickRate": 0,
            "movementIntervalMs": 150,
            "chordWindowMs": 60,
            "monsterWanderIntervalMs": { "min": 500, "max": 1000 }
        })");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.field(), "tickRate");
        EXPECT_THAT(error.what(), HasSubstr("at least 1"));
    }
}

TEST(ContentLoading, AnIntegerTooLargeForTheGameIsRejected)
{
    try {
        makeGameFromConfigJson(R"({
            "tickRate": 20,
            "movementIntervalMs": 99999999999,
            "chordWindowMs": 60,
            "monsterWanderIntervalMs": { "min": 500, "max": 1000 }
        })");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.field(), "movementIntervalMs");
        EXPECT_THAT(error.what(), HasSubstr("out of range"));
    }
}

TEST(ContentLoading, AWanderRangeWhoseMinExceedsItsMaxIsRejected)
{
    try {
        makeGameFromConfigJson(R"({
            "tickRate": 20,
            "movementIntervalMs": 150,
            "chordWindowMs": 60,
            "monsterWanderIntervalMs": { "min": 1000, "max": 500 }
        })");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.field(), "monsterWanderIntervalMs.max");
        EXPECT_THAT(error.what(), HasSubstr("min"));
    }
}

TEST(ContentLoading, AMissingConfigFileIsRejectedNamingTheFile)
{
    try {
        makeGameFromContent(ContentFiles{});
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_EQ(error.file(), "config.json");
        EXPECT_THAT(error.what(), HasSubstr("missing"));
    }
}

TEST(ContentLoading, AGameCanBeBuiltFromAFixtureDirectory)
{
    const Game game = makeGameFromFixture("minimal");

    EXPECT_EQ(game.config().tickRate, 25);
    EXPECT_EQ(game.config().movementIntervalMs, 120);
    EXPECT_EQ(game.config().chordWindowMs, 50);
}

TEST(ContentLoading, AFixtureDirectoryWithoutAConfigFileIsRejectedNamingThePath)
{
    try {
        makeGameFromFixture("does-not-exist");
        FAIL() << "expected ContentError";
    }
    catch (const ContentError& error) {
        EXPECT_THAT(error.file(), HasSubstr("does-not-exist"));
        EXPECT_THAT(error.file(), HasSubstr("config.json"));
        EXPECT_THAT(error.what(), HasSubstr("cannot be read"));
    }
}

TEST(ContentLoading, TheShippedGameDataLoadsWithTheSpecTimings)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());

    EXPECT_EQ(content.config.tickRate, 20);
    EXPECT_EQ(content.config.movementIntervalMs, 150);
    EXPECT_EQ(content.config.chordWindowMs, 60);
    EXPECT_EQ(content.config.monsterWanderIntervalMs.min, 500);
    EXPECT_EQ(content.config.monsterWanderIntervalMs.max, 1000);
}

} // namespace
} // namespace dungeon::test
