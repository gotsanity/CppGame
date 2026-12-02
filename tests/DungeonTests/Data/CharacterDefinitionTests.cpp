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

std::string classJson(const std::string& hitDie, const std::string& saves, const std::string& weaponAbility)
{
    return R"({ "classes": [ { "id": "fighter", "name": "Fighter", "hitDie": )" + hitDie + R"(,
        "savingThrows": )" + saves + R"(,
        "startingGear": { "weapon": { "name": "Sword", "damage": "1d8", "ability": ")" + weaponAbility + R"(" } } } ] })";
}

TEST(CharacterDefinitions, AClassWithoutArmourOrShieldLoads)
{
    const ContentSet content =
        loadContent(ContentFiles{{"config.json", config}, {"classes.json", classJson("10", R"(["str"])", "str")}});
    ASSERT_EQ(content.classes.size(), 1u);
    EXPECT_EQ(content.classes[0].hitDie, 10);
    EXPECT_FALSE(content.classes[0].startingGear.armour.has_value());
    EXPECT_TRUE(content.classes[0].startingGear.items.empty());
}

TEST(CharacterDefinitions, AHitDieMustBeA5eHitDie)
{
    const ContentError error = loadError("classes.json", classJson("7", R"(["str"])", "str"));
    EXPECT_EQ(error.file(), "classes.json");
    EXPECT_EQ(error.field(), "classes[0].hitDie");
}

TEST(CharacterDefinitions, SavingThrowsMustNameAbilities)
{
    const ContentError error = loadError("classes.json", classJson("10", R"(["str", "luck"])", "str"));
    EXPECT_EQ(error.field(), "classes[0].savingThrows[1]");
    EXPECT_THAT(error.problem(), HasSubstr("luck"));
}

TEST(CharacterDefinitions, AWeaponAbilityMustBeAnAbility)
{
    const ContentError error = loadError("classes.json", classJson("10", R"([])", "might"));
    EXPECT_EQ(error.field(), "classes[0].startingGear.weapon.ability");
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
