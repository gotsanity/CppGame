// The optional "revealRadius" field of config.json.

#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

const std::string timing = R"(
    "ticksPerSecond": 20,
    "moveIntervalMs": 150,
    "chordWindowMs": 60,
    "monsterWanderIntervalMs": { "min": 500, "max": 1000 })";

std::string configWithRevealRadius(const std::string& radiusJson)
{
    return "{" + timing + R"(, "revealRadius": )" + radiusJson + "}";
}

TEST(RevealConfig, TheRevealRadiusComesFromConfig)
{
    EXPECT_EQ(makeGameFromConfigJson(configWithRevealRadius("4")).settings().revealRadius, 4);
}

TEST(RevealConfig, WithoutARevealRadiusTheDefaultIs3)
{
    EXPECT_EQ(makeGameFromConfigJson("{" + timing + "}").settings().revealRadius, 3);
}

TEST(RevealConfig, TheShippedConfigRevealsWithinRadius3)
{
    EXPECT_EQ(loadContentDirectory(shippedGameDataDirectory()).settings.revealRadius, 3);
}

TEST(RevealConfig, ARevealRadiusBelow1IsRejected)
{
    for (const std::string radius : {"0", "-2"}) {
        try {
            makeGameFromConfigJson(configWithRevealRadius(radius));
            ADD_FAILURE() << "radius " << radius << " was accepted";
        }
        catch (const ContentError& error) {
            EXPECT_EQ(error.field(), "revealRadius");
        }
    }
}

} // namespace
} // namespace dungeon::test
