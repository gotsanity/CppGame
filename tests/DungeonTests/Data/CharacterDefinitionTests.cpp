// classes.json and races.json: loaded into typed definitions, invalid entries named by field.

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
    "monsterWanderIntervalMs": { "min": 500, "max": 1000 } })";

ContentError loadError(const std::string& file, const std::string& json)
{
    try {
        loadContent(ContentFiles{{"config.json", config}, {file, json}});
    }
    catch (const ContentError& error) {
        return error;
    }
    ADD_FAILURE() << "expected a ContentError";
    return ContentError{"", "", ""};
}

const std::string items = R"j({ "items": [
    { "id": "sword", "name": "Sword", "glyph": ")", "kind": "weapon", "weapon": { "damage": "1d8" } },
    { "id": "greatsword", "name": "Greatsword", "glyph": ")", "kind": "weapon",
      "weapon": { "damage": "2d6", "properties": ["heavy", "twoHanded"] } },
    { "id": "shield", "name": "Shield", "glyph": "[", "kind": "shield" },
    { "id": "bolt", "name": "Bolt", "glyph": "/", "kind": "misc", "stackable": true },
    { "id": "potion", "name": "Potion", "glyph": "!", "kind": "consumable", "effect": { "heal": "1d4" } } ] })j";

std::string classJson(const std::string& hitDie, const std::string& saves, const std::string& gear = R"({ "equip": ["sword"] })")
{
    return R"({ "classes": [ { "id": "fighter", "name": "Fighter", "hitDie": )" + hitDie + R"(,
        "savingThrows": )" + saves + R"(, "startingGear": )" + gear + " } ] }";
}

ContentError classError(const std::string& gear)
{
    try {
        loadContent(ContentFiles{{"config.json", config}, {"items.json", items}, {"classes.json", classJson("10", "[]", gear)}});
    }
    catch (const ContentError& error) {
        return error;
    }
    ADD_FAILURE() << "expected a ContentError";
    return ContentError{"", "", ""};
}

TEST(CharacterDefinitions, StartingGearNamesItemsToEquipAndCarry)
{
    const ContentSet content = loadContent(ContentFiles{{"config.json", config}, {"items.json", items},
        {"classes.json", classJson("10", R"(["str"])",
            R"({ "equip": ["sword", "shield"], "items": [ { "item": "bolt", "quantity": 20 } ] })")}});
    ASSERT_EQ(content.classes.size(), 1u);
    EXPECT_EQ(content.classes[0].hitDie, 10);
    const StartingGear& gear = content.classes[0].startingGear;
    ASSERT_EQ(gear.equipped.size(), 2u);
    EXPECT_EQ(content.items[gear.equipped[0]].id, "sword");
    EXPECT_EQ(content.items[gear.equipped[1]].id, "shield");
    ASSERT_EQ(gear.items.size(), 1u);
    EXPECT_EQ(content.items[gear.items[0].item].id, "bolt");
    EXPECT_EQ(gear.items[0].quantity, 20);
}

TEST(CharacterDefinitions, StartingGearMustNameKnownItems)
{
    const ContentError error = classError(R"({ "equip": ["axe"] })");
    EXPECT_EQ(error.file(), "classes.json");
    EXPECT_EQ(error.field(), "classes[0].startingGear.equip[0]");
    EXPECT_THAT(error.problem(), HasSubstr("axe"));
}

TEST(CharacterDefinitions, StartingGearMustBeEquippableTogether)
{
    EXPECT_EQ(classError(R"({ "equip": ["potion"] })").field(), "classes[0].startingGear.equip[0]");
    EXPECT_EQ(classError(R"({ "equip": ["greatsword", "shield"] })").field(), "classes[0].startingGear.equip[1]");
    EXPECT_EQ(classError(R"({ "equip": ["sword", "sword"] })").field(), "classes[0].startingGear.equip[1]");
    EXPECT_EQ(classError(R"({ "items": [ { "item": "sword", "quantity": 2 } ] })").field(),
        "classes[0].startingGear.items[0].quantity");
}

TEST(CharacterDefinitions, AHitDieMustBeA5eHitDie)
{
    const ContentError error = loadError("classes.json", classJson("7", R"(["str"])", "{}"));
    EXPECT_EQ(error.file(), "classes.json");
    EXPECT_EQ(error.field(), "classes[0].hitDie");
}

TEST(CharacterDefinitions, SavingThrowsMustNameAbilities)
{
    const ContentError error = loadError("classes.json", classJson("10", R"(["str", "luck"])", "{}"));
    EXPECT_EQ(error.field(), "classes[0].savingThrows[1]");
    EXPECT_THAT(error.problem(), HasSubstr("luck"));
}

TEST(CharacterDefinitions, ARaceSizeIsSmallOrMedium)
{
    const std::string race = R"({ "races": [ { "id": "halfling", "name": "Halfling", "speed": 25, "size": "tiny",
        "abilityBonuses": {}, "trait": { "id": "t", "name": "T", "description": "d" } } ] })";
    EXPECT_EQ(loadError("races.json", race).field(), "races[0].size");
}

TEST(CharacterDefinitions, RacialBonusesMayOnlyNameAbilities)
{
    const ContentError error = loadError("races.json", R"({ "races": [ { "id": "elf", "name": "Elf", "speed": 30,
        "abilityBonuses": { "dex": 2, "agility": 1 },
        "trait": { "id": "t", "name": "T", "description": "d" } } ] })");
    EXPECT_EQ(error.file(), "races.json");
    EXPECT_EQ(error.field(), "races[0].abilityBonuses.agility");
}

TEST(CharacterDefinitions, ARaceNeedsATrait)
{
    const ContentError error = loadError("races.json", R"({ "races": [ { "id": "elf", "name": "Elf", "speed": 30,
        "abilityBonuses": { "dex": 2 } } ] })");
    EXPECT_EQ(error.field(), "races[0].trait");
}

TEST(CharacterDefinitions, DuplicateIdsAreRejected)
{
    const std::string race = R"({ "id": "elf", "name": "Elf", "speed": 30, "abilityBonuses": {},
        "trait": { "id": "t", "name": "T", "description": "d" } })";
    const ContentError error = loadError("races.json", R"({ "races": [ )" + race + ", " + race + " ] }");
    EXPECT_EQ(error.field(), "races[1].id");
}

} // namespace
} // namespace dungeon::test
