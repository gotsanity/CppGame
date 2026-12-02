// monsters.json: the monster definitions (name, glyph, stats, detection radius, wander interval).

#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::HasSubstr;

const std::string config = R"({
    "ticksPerSecond": 20,
    "moveIntervalMs": 150,
    "chordWindowMs": 60,
    "monsterWanderIntervalMs": { "min": 500, "max": 1000 }
})";

ContentSet loadMonsters(const std::string& monstersJson)
{
    return loadContent(ContentFiles{{"config.json", config}, {"monsters.json", monstersJson}});
}

const std::string goblin = R"({
    "id": "goblin", "name": "Goblin", "glyph": "g",
    "stats": { "hitPoints": 7, "armourClass": 15, "speed": 30,
               "abilities": { "str": 8, "dex": 14, "con": 10, "int": 10, "wis": 8, "cha": 8 } },
    "detectionRadius": 6
})";

ContentError loadExpectingError(const std::string& monstersJson)
{
    try {
        loadMonsters(monstersJson);
    }
    catch (const ContentError& error) {
        return error;
    }
    ADD_FAILURE() << "expected ContentError";
    return ContentError{"", "", ""};
}

TEST(MonsterDefinitions, AreLoadedFromMonstersJson)
{
    const ContentSet content = loadMonsters(R"({ "monsters": [ )" + goblin + R"( ] })");

    ASSERT_EQ(content.monsters.size(), 1u);
    const MonsterDefinition& monster = content.monsters[0];
    EXPECT_EQ(monster.id, "goblin");
    EXPECT_EQ(monster.name, "Goblin");
    EXPECT_EQ(monster.glyph, 'g');
    EXPECT_EQ(monster.stats.hitPoints, 7);
    EXPECT_EQ(monster.stats.armourClass, 15);
    EXPECT_EQ(monster.stats.speed, 30);
    EXPECT_EQ(monster.stats.abilities.strength, 8);
    EXPECT_EQ(monster.stats.abilities.dexterity, 14);
    EXPECT_EQ(monster.stats.abilities.constitution, 10);
    EXPECT_EQ(monster.stats.abilities.intelligence, 10);
    EXPECT_EQ(monster.stats.abilities.wisdom, 8);
    EXPECT_EQ(monster.stats.abilities.charisma, 8);
    EXPECT_EQ(monster.detectionRadius, 6);
}

TEST(MonsterDefinitions, WanderIntervalDefaultsToTheConfigSetting)
{
    const ContentSet content = loadMonsters(R"({ "monsters": [ )" + goblin + R"( ] })");

    EXPECT_EQ(content.monsters[0].wanderIntervalMs.min, 500);
    EXPECT_EQ(content.monsters[0].wanderIntervalMs.max, 1000);
}

TEST(MonsterDefinitions, AMonsterCanHaveItsOwnWanderInterval)
{
    const ContentSet content = loadMonsters(R"({ "monsters": [ {
        "id": "rat", "name": "Rat", "glyph": "r",
        "stats": { "hitPoints": 1, "armourClass": 10, "speed": 20,
                   "abilities": { "str": 2, "dex": 11, "con": 9, "int": 2, "wis": 10, "cha": 4 } },
        "detectionRadius": 4,
        "wanderIntervalMs": { "min": 300, "max": 450 }
    } ] })");

    EXPECT_EQ(content.monsters[0].wanderIntervalMs.min, 300);
    EXPECT_EQ(content.monsters[0].wanderIntervalMs.max, 450);
}

TEST(MonsterDefinitions, WithoutAMonstersFileThereAreNoMonsters)
{
    const ContentSet content = loadContent(ContentFiles{{"config.json", config}});

    EXPECT_TRUE(content.monsters.empty());
}

TEST(MonsterDefinitions, AMissingFieldIsNamedByIndexAndPath)
{
    const ContentError error = loadExpectingError(R"({ "monsters": [ )" + goblin + R"(, {
        "id": "rat", "name": "Rat", "glyph": "r",
        "stats": { "hitPoints": 1, "armourClass": 10, "speed": 20,
                   "abilities": { "str": 2, "con": 9, "int": 2, "wis": 10, "cha": 4 } },
        "detectionRadius": 4
    } ] })");

    EXPECT_EQ(error.file(), "monsters.json");
    EXPECT_EQ(error.field(), "monsters[1].stats.abilities.dex");
    EXPECT_THAT(error.what(), HasSubstr("missing"));
}

TEST(MonsterDefinitions, AGlyphMustBeOneCharacter)
{
    const ContentError error = loadExpectingError(R"({ "monsters": [ {
        "id": "goblin", "name": "Goblin", "glyph": "gob",
        "stats": { "hitPoints": 7, "armourClass": 15, "speed": 30,
                   "abilities": { "str": 8, "dex": 14, "con": 10, "int": 10, "wis": 8, "cha": 8 } },
        "detectionRadius": 6
    } ] })");

    EXPECT_EQ(error.field(), "monsters[0].glyph");
    EXPECT_THAT(error.what(), HasSubstr("one character"));
}

TEST(MonsterDefinitions, ANameMustBeAString)
{
    const ContentError error = loadExpectingError(R"({ "monsters": [ {
        "id": "goblin", "name": 12, "glyph": "g",
        "stats": { "hitPoints": 7, "armourClass": 15, "speed": 30,
                   "abilities": { "str": 8, "dex": 14, "con": 10, "int": 10, "wis": 8, "cha": 8 } },
        "detectionRadius": 6
    } ] })");

    EXPECT_EQ(error.field(), "monsters[0].name");
    EXPECT_THAT(error.what(), HasSubstr("expected a string"));
}

TEST(MonsterDefinitions, MonstersMustBeAnArray)
{
    const ContentError error = loadExpectingError(R"({ "monsters": { "goblin": 1 } })");

    EXPECT_EQ(error.field(), "monsters");
    EXPECT_THAT(error.what(), HasSubstr("expected an array"));
}

TEST(MonsterDefinitions, IdsMustBeUnique)
{
    const ContentError error = loadExpectingError(R"({ "monsters": [ )" + goblin + ", " + goblin + R"( ] })");

    EXPECT_EQ(error.field(), "monsters[1].id");
    EXPECT_THAT(error.what(), HasSubstr("duplicate"));
}

TEST(MonsterDefinitions, TheShippedMonstersLoad)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());

    EXPECT_FALSE(content.monsters.empty());
}

} // namespace
} // namespace dungeon::test
