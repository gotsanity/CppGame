// items.json (item definitions) and loot.json (what monsters drop).

#include "Support/ItemTestSupport.h"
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

const std::string monsters = R"({ "monsters": [ )" + StagedMonster{"goblin", 'g'}.json() + " ] }";

ContentSet loadItems(const std::string& itemsJson, const std::string& lootJson = {})
{
    ContentFiles files{{"config.json", config}, {"monsters.json", monsters}, {"items.json", itemsJson}};
    if (!lootJson.empty()) {
        files.emplace("loot.json", lootJson);
    }
    return loadContent(files);
}

ContentError loadExpectingError(const std::string& itemsJson, const std::string& lootJson = {})
{
    try {
        loadItems(itemsJson, lootJson);
    }
    catch (const ContentError& error) {
        return error;
    }
    ADD_FAILURE() << "expected ContentError";
    return ContentError{"", "", ""};
}

TEST(ItemDefinitions, AreLoadedFromItemsJson)
{
    const ContentSet content = loadItems(standardItemsFile());

    ASSERT_EQ(content.items.size(), 2u);
    const ItemDefinition& potion = content.items[0];
    EXPECT_EQ(potion.id, "potion");
    EXPECT_EQ(potion.name, "Potion of Healing");
    EXPECT_EQ(potion.glyph, '!');
    EXPECT_EQ(potion.kind, ItemKind::Consumable);
    EXPECT_TRUE(potion.stackable);
    ASSERT_TRUE(potion.effect.has_value());
    EXPECT_EQ(potion.effect->heal, (DiceExpression{2, 4, 2}));
    EXPECT_EQ(content.items[1].kind, ItemKind::Weapon);
    EXPECT_FALSE(content.items[1].stackable);
}

TEST(ItemDefinitions, StackableCanBeSetExplicitlyAndValueIsOptional)
{
    const ContentSet content = loadItems(itemsFile(
        R"({ "id": "arrow", "name": "Arrow", "glyph": "/", "kind": "misc", "stackable": true, "value": 1 })"));

    EXPECT_TRUE(content.items[0].stackable);
    EXPECT_EQ(content.items[0].value, 1);
}

TEST(ItemDefinitions, AnUnknownKindIsRejected)
{
    const ContentError error =
        loadExpectingError(itemsFile(R"({ "id": "x", "name": "X", "glyph": "x", "kind": "spoon" })"));

    EXPECT_EQ(error.file(), "items.json");
    EXPECT_EQ(error.field(), "items[0].kind");
}

TEST(ItemDefinitions, AConsumableNeedsAnEffect)
{
    const ContentError error =
        loadExpectingError(itemsFile(R"({ "id": "x", "name": "X", "glyph": "x", "kind": "consumable" })"));

    EXPECT_EQ(error.field(), "items[0].effect");
}

TEST(ItemDefinitions, BadHealingDiceAreNamedByField)
{
    const ContentError error = loadExpectingError(itemsFile(healingPotionJson("potion", "2x4")));

    EXPECT_EQ(error.field(), "items[0].effect.heal");
}

TEST(ItemDefinitions, IdsMustBeUnique)
{
    const ContentError error = loadExpectingError(itemsFile(plainItemJson("dagger") + ", " + plainItemJson("dagger")));

    EXPECT_EQ(error.field(), "items[1].id");
    EXPECT_THAT(error.what(), HasSubstr("duplicate"));
}

TEST(LootTables, AreLoadedFromLootJson)
{
    const ContentSet content = loadItems(standardItemsFile(), R"({
        "default": { "gold": "1d6", "itemChancePercent": 25, "items": [ { "item": "potion", "weight": 3, "quantity": 2 } ] },
        "monsters": { "goblin": { "gold": "2d6" } } })");

    const LootTable& fallback = content.loot.fallback;
    EXPECT_EQ(fallback.gold, (DiceExpression{1, 6, 0}));
    EXPECT_EQ(fallback.itemChancePercent, 25);
    ASSERT_EQ(fallback.items.size(), 1u);
    EXPECT_EQ(fallback.items[0].item, 0u);
    EXPECT_EQ(fallback.items[0].weight, 3);
    EXPECT_EQ(fallback.items[0].quantity, 2);
    EXPECT_EQ(content.loot.forMonster("goblin").gold, (DiceExpression{2, 6, 0}));
    EXPECT_EQ(&content.loot.forMonster("rat"), &content.loot.fallback);
}

TEST(LootTables, AnUnknownItemIsRejected)
{
    const ContentError error =
        loadExpectingError(standardItemsFile(), R"({ "default": { "items": [ { "item": "sword" } ] } })");

    EXPECT_EQ(error.file(), "loot.json");
    EXPECT_EQ(error.field(), "default.items[0].item");
}

TEST(LootTables, AnUnknownMonsterIsRejected)
{
    const ContentError error = loadExpectingError(standardItemsFile(), R"({ "monsters": { "dragon": {} } })");

    EXPECT_EQ(error.field(), "monsters.dragon");
}

TEST(LootTables, TheItemChanceMustBeAPercentage)
{
    const ContentError error = loadExpectingError(standardItemsFile(), R"({ "default": { "itemChancePercent": 101 } })");

    EXPECT_EQ(error.field(), "default.itemChancePercent");
}

TEST(LootTables, OnlyStackableItemsDropMoreThanOne)
{
    const ContentError error =
        loadExpectingError(standardItemsFile(), R"({ "default": { "items": [ { "item": "dagger", "quantity": 2 } ] } })");

    EXPECT_EQ(error.field(), "default.items[0].quantity");
}

TEST(ItemData, TheShippedItemsAndLootLoad)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());

    EXPECT_FALSE(content.items.empty());
    EXPECT_TRUE(content.loot.fallback.gold.has_value());
}

// --- Weapon and armour stats (equipment) -------------------------------------------------------

std::string weaponJson(const std::string& weapon, const std::string& extraItems = {})
{
    return itemsFile(R"j({ "id": "w", "name": "W", "glyph": ")", "kind": "weapon", "weapon": )j" + weapon + " }"
        + extraItems);
}

TEST(ItemData, WeaponStatsAndPropertiesAreLoaded)
{
    const ContentSet content = loadItems(weaponJson(R"({ "damage": "1d8", "damageType": "slashing",
        "properties": ["finesse", "light", "reach"], "versatile": "1d10",
        "ranged": { "range": 80, "ammo": "arrow" } })",
        R"(, { "id": "arrow", "name": "Arrow", "glyph": "/", "kind": "misc", "stackable": true })"));
    const WeaponStats& weapon = *content.items[0].weapon;
    EXPECT_EQ(weapon.damage, (DiceExpression{1, 8, 0}));
    EXPECT_EQ(weapon.damageType, DamageType::Slashing);
    EXPECT_TRUE(weapon.finesse);
    EXPECT_TRUE(weapon.light);
    EXPECT_TRUE(weapon.reach);
    EXPECT_FALSE(weapon.heavy);
    EXPECT_FALSE(weapon.twoHanded);
    EXPECT_EQ(weapon.versatile, (DiceExpression{1, 10, 0}));
    ASSERT_TRUE(weapon.ranged.has_value());
    EXPECT_EQ(weapon.ranged->rangeFeet, 80);
    EXPECT_EQ(weapon.ranged->ammoItem, 1u);
}

TEST(ItemData, AWeaponWithoutStatsIsImprovised)
{
    const ContentSet content = loadItems(standardItemsFile());
    ASSERT_TRUE(content.items[1].weapon.has_value());
    EXPECT_EQ(content.items[1].weapon->damage, (DiceExpression{1, 4, 0}));
}

TEST(ItemData, BadWeaponStatsAreRejected)
{
    EXPECT_EQ(loadExpectingError(weaponJson(R"({ "damage": "1d8", "properties": ["sharp"] })")).field(),
        "items[0].weapon.properties[0]");
    EXPECT_EQ(loadExpectingError(weaponJson(R"({ "damage": "1d8", "damageType": "cheese" })")).field(),
        "items[0].weapon.damageType");
    EXPECT_EQ(loadExpectingError(weaponJson(R"({ "damage": "1d8", "ranged": { "range": 80, "ammo": "rock" } })")).field(),
        "items[0].weapon.ranged.ammo");
    EXPECT_EQ(loadExpectingError(itemsFile(
        R"({ "id": "c", "name": "C", "glyph": "(", "kind": "cloak", "weapon": { "damage": "1d4" } })")).field(),
        "items[0].weapon");
}

TEST(ItemData, ArmourStatsAreLoadedAndAShieldDefaultsToPlusTwo)
{
    const ContentSet content = loadItems(itemsFile(R"({ "id": "a", "name": "A", "glyph": "[", "kind": "armour",
        "armour": { "category": "medium", "baseArmourClass": 14 } },
        { "id": "s", "name": "S", "glyph": "[", "kind": "shield" })"));
    EXPECT_EQ(content.items[0].armour->category, ArmourCategory::Medium);
    EXPECT_EQ(content.items[0].armour->armourClass, 14);
    EXPECT_EQ(content.items[1].armour->category, ArmourCategory::Shield);
    EXPECT_EQ(content.items[1].armour->armourClass, 2);
}

TEST(ItemData, BadArmourStatsAreRejected)
{
    EXPECT_EQ(loadExpectingError(itemsFile(R"({ "id": "a", "name": "A", "glyph": "[", "kind": "armour" })")).field(),
        "items[0].armour");
    EXPECT_EQ(loadExpectingError(itemsFile(R"({ "id": "a", "name": "A", "glyph": "[", "kind": "armour",
        "armour": { "category": "cardboard", "baseArmourClass": 11 } })")).field(), "items[0].armour.category");
    EXPECT_EQ(loadExpectingError(itemsFile(R"({ "id": "a", "name": "A", "glyph": "[", "kind": "armour",
        "armour": { "category": "shield" } })")).field(), "items[0].armour.category");
}

} // namespace
} // namespace dungeon::test
