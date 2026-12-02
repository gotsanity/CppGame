// properties.json (magic item properties) and loot.json's "magic" depth bands: bad data is a
// ContentError naming the file and field.

#include "Support/MagicItemTestSupport.h"
#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <string>

namespace dungeon::test {
namespace {

using ::testing::HasSubstr;

const std::string minimalConfig = R"({ "ticksPerSecond": 20, "moveIntervalMs": 150, "chordWindowMs": 60,
    "monsterWanderIntervalMs": { "min": 500, "max": 1000 } })";

ContentError loadExpectingError(const std::string& propertiesJson, const std::string& lootJson = "{}")
{
    try {
        loadContent(ContentFiles{{"config.json", minimalConfig}, {"items.json", magicGearItems()},
            {"properties.json", propertiesJson}, {"loot.json", lootJson}});
    }
    catch (const ContentError& error) {
        return error;
    }
    ADD_FAILURE() << "expected ContentError";
    return ContentError{"", "", ""};
}

std::string oneProperty(const std::string& kinds, const std::string& effect)
{
    return R"({ "properties": [ { "id": "p", "name": "P", "kinds": )" + kinds + R"(, "effect": )" + effect + " } ] }";
}

TEST(MagicData, PropertiesAreLoaded)
{
    const ContentSet content = loadContent(ContentFiles{{"config.json", minimalConfig},
        {"items.json", magicGearItems()}, {"properties.json", magicPropertiesFile()}});

    ASSERT_EQ(content.properties.size(), 6u);
    EXPECT_EQ(content.properties[0].name, "Flaming");
    EXPECT_EQ(content.properties[0].value, 200);
    EXPECT_EQ(content.properties[5].minDepth, 5);
}

TEST(MagicData, TheShippedPropertiesAndDepthBandsLoad)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());

    EXPECT_FALSE(content.properties.empty());
    EXPECT_FALSE(content.loot.magic.bands.empty());
    for (const char* id : {"flaming", "vampiric", "swift"}) {
        EXPECT_TRUE(std::any_of(content.properties.begin(), content.properties.end(),
            [&](const PropertyDefinition& property) { return property.id == id; }))
            << id;
    }
}

TEST(MagicData, APropertyNeedsAnEffect)
{
    const ContentError error = loadExpectingError(oneProperty(R"(["ring"])", "{}"));
    EXPECT_EQ(error.file(), "properties.json");
    EXPECT_EQ(error.field(), "properties[0].effect");
}

TEST(MagicData, OnHitEffectsOnlyGoOnWeapons)
{
    const ContentError error =
        loadExpectingError(oneProperty(R"(["weapon", "ring"])", R"({ "lifeStealPercent": 50 })"));
    EXPECT_EQ(error.field(), "properties[0].kinds");
}

TEST(MagicData, PotionsCantCarryProperties)
{
    const ContentError error = loadExpectingError(oneProperty(R"(["consumable"])", R"({ "speedBonus": 10 })"));
    EXPECT_EQ(error.field(), "properties[0].kinds[0]");
}

TEST(MagicData, AnUnknownResistanceIsAnError)
{
    const ContentError error = loadExpectingError(oneProperty(R"(["ring"])", R"({ "resistances": ["lava"] })"));
    EXPECT_EQ(error.field(), "properties[0].effect.resistances[0]");
}

TEST(MagicData, ABandCannotRollPastPlusThree)
{
    const ContentError error = loadExpectingError(magicPropertiesFile(), R"({ "magic": { "bands": [
        { "minDepth": 1, "chancePercent": 50, "enhancementWeights": [1, 1, 1, 1, 1] } ] } })");
    EXPECT_EQ(error.file(), "loot.json");
    EXPECT_EQ(error.field(), "magic.bands[0].enhancementWeights");
    EXPECT_THAT(error.problem(), HasSubstr("+3"));
}

TEST(MagicData, ABandsChanceIsAPercentage)
{
    const ContentError error = loadExpectingError(magicPropertiesFile(), R"({ "magic": { "bands": [
        { "minDepth": 1, "chancePercent": 101 } ] } })");
    EXPECT_EQ(error.field(), "magic.bands[0].chancePercent");
}

} // namespace
} // namespace dungeon::test
