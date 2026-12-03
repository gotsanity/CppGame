// spells.json (spell definitions and slot tables), classes.json "spellcasting", and monster
// creature types: what loads, what is rejected, and the shipped data.

#include "Support/TestData.h"
#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <string>

namespace dungeon::test {
namespace {

const std::string config = R"({
    "ticksPerSecond": 20, "moveIntervalMs": 150, "chordWindowMs": 60,
    "monsterWanderIntervalMs": { "min": 500, "max": 1000 } })";

std::string spellsFile(const std::string& spell, const std::string& tables = R"("full": [ { "level": 1, "slots": [2] } ])")
{
    return R"({ "slotTables": { )" + tables + R"( }, "spells": [ )" + spell + " ] }";
}

const std::string sacredFlame = R"({ "id": "sacred_flame", "name": "Sacred Flame", "level": 0, "classes": ["cleric"],
    "range": 60, "resolution": "save", "save": { "ability": "dex", "onSuccess": "none" },
    "effect": "damage", "dice": "1d8", "damageType": "radiant", "cantripScaling": true })";

ContentError loadExpectingError(const ContentFiles& files)
{
    try {
        loadContent(files);
    }
    catch (const ContentError& error) {
        return error;
    }
    ADD_FAILURE() << "expected a ContentError";
    return ContentError{"", "", ""};
}

ContentError spellError(const std::string& spell)
{
    return loadExpectingError({{"config.json", config}, {"spells.json", spellsFile(spell)}});
}

const SpellDefinition* spellNamed(const ContentSet& content, const std::string& id)
{
    const auto found = std::find_if(
        content.spells.begin(), content.spells.end(), [&](const SpellDefinition& spell) { return spell.id == id; });
    return found == content.spells.end() ? nullptr : &*found;
}

TEST(SpellData, LoadsASpell)
{
    const ContentSet content = loadContent({{"config.json", config}, {"spells.json", spellsFile(sacredFlame)}});
    ASSERT_EQ(content.spells.size(), 1u);
    const SpellDefinition& spell = content.spells[0];
    EXPECT_EQ(spell.name, "Sacred Flame");
    EXPECT_EQ(spell.level, 0);
    EXPECT_EQ(spell.range, 12); // 60 ft
    EXPECT_EQ(spell.resolution, SpellResolution::SavingThrow);
    EXPECT_EQ(spell.saveAbility, Ability::Dexterity);
    EXPECT_FALSE(spell.halfOnSave);
    EXPECT_EQ(spell.damageType, DamageType::Radiant);
    EXPECT_TRUE(spell.scalesWithLevel);
}

TEST(SpellData, RejectsSpellLevelsOutsideZeroToThree)
{
    std::string fourth = sacredFlame;
    fourth.replace(fourth.find(R"("level": 0)"), 10, R"("level": 4)");
    EXPECT_EQ(spellError(fourth).field(), "spells[0].level");
}

TEST(SpellData, RejectsAnAreaSpellWithoutASavingThrow)
{
    EXPECT_EQ(spellError(R"({ "id": "x", "name": "X", "level": 1, "classes": [], "range": 60, "area": "3x3",
        "resolution": "attack", "effect": "damage", "dice": "1d6" })").field(), "spells[0].area");
}

TEST(SpellData, RejectsAClassThatNamesAnUnknownSlotTable)
{
    const ContentError error = loadExpectingError({
        {"config.json", config},
        {"spells.json", spellsFile(sacredFlame)},
        {"classes.json", R"({ "classes": [ { "id": "cleric", "name": "Cleric", "hitDie": 8, "savingThrows": [],
            "startingGear": {}, "spellcasting": { "ability": "wis", "slots": "half" } } ] })"},
    });
    EXPECT_EQ(error.field(), "classes[0].spellcasting.slots");
}

TEST(SpellData, TheShippedDataHasTheIconicSpellsAndThe5eFullCasterTable)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());
    for (const char* id : {"sacred_flame", "cure_wounds", "guiding_bolt", "spiritual_weapon", "fire_bolt",
             "magic_missile", "burning_hands", "fireball"}) {
        EXPECT_NE(spellNamed(content, id), nullptr) << id;
    }
    ASSERT_NE(spellNamed(content, "fireball"), nullptr);
    EXPECT_EQ(spellNamed(content, "fireball")->level, 3);
    EXPECT_EQ(spellNamed(content, "fireball")->areaRadius, 1);
    EXPECT_EQ(spellNamed(content, "burning_hands")->areaRadius, 1);

    const auto cleric = std::find_if(
        content.classes.begin(), content.classes.end(), [](const ClassDefinition& c) { return c.id == "cleric"; });
    ASSERT_NE(cleric, content.classes.end());
    ASSERT_TRUE(cleric->spellcasting.has_value());
    EXPECT_EQ(cleric->spellcasting->ability, Ability::Wisdom);
    ASSERT_EQ(cleric->spellcasting->slotTable.size(), 20u);
    EXPECT_EQ(cleric->spellcasting->slotTable[4], (SpellSlots{4, 3, 2})); // level 5
    EXPECT_EQ(cleric->spellcasting->slotTable[19], (SpellSlots{4, 3, 3, 3, 3, 2, 2, 1, 1}));

    for (const MonsterDefinition& monster : content.monsters) {
        const bool undead = monster.id == "skeleton" || monster.id == "zombie" || monster.id == "ghoul";
        EXPECT_EQ(monster.isUndead(), undead) << monster.id;
    }
}

// --- Scrolls and the Wizard's starting spellbook -------------------------------------------------

std::string scrollItems(const std::string& extra)
{
    return R"({ "items": [ { "id": "scroll", "name": "Scroll of Sacred Flame", "glyph": "?", "kind": "scroll", )"
        + extra + " } ] }";
}

TEST(ScrollData, AScrollNamesTheSpellWrittenOnIt)
{
    const ContentSet content = loadContent({{"config.json", config}, {"spells.json", spellsFile(sacredFlame)},
        {"items.json", scrollItems(R"("spell": "sacred_flame")")}});
    ASSERT_EQ(content.items.size(), 1u);
    ASSERT_TRUE(content.items[0].spell.has_value());
    EXPECT_EQ(content.spells[*content.items[0].spell].id, "sacred_flame");
    EXPECT_TRUE(content.items[0].stackable);
}

TEST(ScrollData, RejectsAScrollOfAnUnknownSpell)
{
    const ContentError error = loadExpectingError({{"config.json", config}, {"spells.json", spellsFile(sacredFlame)},
        {"items.json", scrollItems(R"("spell": "wish")")}});
    EXPECT_EQ(error.field(), "items[0].spell");
}

TEST(ScrollData, OnlyAScrollHoldsASpell)
{
    const ContentError error = loadExpectingError({{"config.json", config}, {"spells.json", spellsFile(sacredFlame)},
        {"items.json", R"({ "items": [ { "id": "ring", "name": "Ring", "glyph": "=", "kind": "ring",
            "spell": "sacred_flame" } ] })"}});
    EXPECT_EQ(error.field(), "items[0].spell");
}

TEST(ScrollData, RejectsStartingSpellsThatAreNotInSpellsJson)
{
    const ContentError error = loadExpectingError({
        {"config.json", config},
        {"spells.json", spellsFile(sacredFlame)},
        {"classes.json", R"({ "classes": [ { "id": "wizard", "name": "Wizard", "hitDie": 6, "savingThrows": [],
            "startingGear": {}, "spellcasting": { "ability": "int", "slots": "full", "spellList": "known",
            "startingSpells": ["sacred_flame", "wish"] } } ] })"},
    });
    EXPECT_EQ(error.field(), "classes[0].spellcasting.startingSpells[1]");
}

TEST(ScrollData, OnlyASpellbookCasterHasStartingSpells)
{
    const ContentError error = loadExpectingError({
        {"config.json", config},
        {"spells.json", spellsFile(sacredFlame)},
        {"classes.json", R"({ "classes": [ { "id": "cleric", "name": "Cleric", "hitDie": 8, "savingThrows": [],
            "startingGear": {}, "spellcasting": { "ability": "wis", "slots": "full", "spellList": "class",
            "startingSpells": ["sacred_flame"] } } ] })"},
    });
    EXPECT_EQ(error.field(), "classes[0].spellcasting.startingSpells");
}

TEST(ScrollData, TheShippedWizardStartsWithThreeCantripsAndItsFirstLevelSpellsAndHasArcaneRecovery)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());
    const auto wizard = std::find_if(
        content.classes.begin(), content.classes.end(), [](const ClassDefinition& c) { return c.id == "wizard"; });
    ASSERT_NE(wizard, content.classes.end());
    ASSERT_TRUE(wizard->spellcasting.has_value());
    int cantrips = 0;
    int firstLevel = 0;
    for (const std::string& id : wizard->spellcasting->startingSpells) {
        const SpellDefinition* spell = spellNamed(content, id);
        ASSERT_NE(spell, nullptr) << id;
        EXPECT_THAT(spell->classes, ::testing::Contains("wizard")) << id;
        EXPECT_LE(spell->level, 1) << id;
        ++(spell->level == 0 ? cantrips : firstLevel);
    }
    EXPECT_EQ(cantrips, 3);
    EXPECT_GE(firstLevel, 3);
    EXPECT_TRUE(std::any_of(wizard->features.begin(), wizard->features.end(),
        [](const ClassFeature& feature) { return feature.id == "arcane_recovery" && feature.level == 1; }));
}

TEST(ScrollData, EveryShippedLevelledWizardSpellHasAScrollInTheLootAndTheMerchantsStock)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());
    for (std::size_t spell = 0; spell < content.spells.size(); ++spell) {
        const SpellDefinition& definition = content.spells[spell];
        const bool wizardSpell = std::find(definition.classes.begin(), definition.classes.end(), "wizard")
            != definition.classes.end();
        if (!wizardSpell || definition.level == 0) {
            continue;
        }
        const auto scroll = std::find_if(content.items.begin(), content.items.end(),
            [&](const ItemDefinition& item) { return item.spell == spell; });
        ASSERT_NE(scroll, content.items.end()) << definition.id;
        EXPECT_EQ(scroll->kind, ItemKind::Scroll);
        const auto index = static_cast<std::size_t>(scroll - content.items.begin());
        const auto& loot = content.loot.fallback.items;
        const auto inLoot = std::find_if(loot.begin(), loot.end(), [&](const LootEntry& e) { return e.item == index; });
        ASSERT_NE(inLoot, loot.end()) << definition.id;
        EXPECT_GT(inLoot->minDepth, (definition.level - 1) * 2) << definition.id; // deeper spells drop deeper
        const auto& wares = content.merchant.wares;
        EXPECT_TRUE(std::any_of(wares.begin(), wares.end(), [&](const auto& ware) { return ware.item == index; }))
            << definition.id;
    }
}

} // namespace
} // namespace dungeon::test
