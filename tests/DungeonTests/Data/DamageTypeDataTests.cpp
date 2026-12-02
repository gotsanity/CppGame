// Damage types in the data: an optional 5e "damageType" on each monster attack (attack,
// rangedAttack, spell) and the racial trait effects that use them ("resistances") or reroll
// attack dice ("rerollNaturalOnes").

#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <string>

namespace dungeon::test {
namespace {

using ::testing::ElementsAre;
using ::testing::HasSubstr;

const std::string config = R"({
    "ticksPerSecond": 20, "moveIntervalMs": 150, "chordWindowMs": 60,
    "monsterWanderIntervalMs": { "min": 500, "max": 1000 } })";

ContentSet load(const std::string& file, const std::string& json)
{
    return loadContent(ContentFiles{{"config.json", config}, {file, json}});
}

ContentError loadError(const std::string& file, const std::string& json)
{
    try {
        load(file, json);
    }
    catch (const ContentError& error) {
        return error;
    }
    ADD_FAILURE() << "expected a ContentError";
    return ContentError{"", "", ""};
}

// A spider whose bite is `attackJson`, plus `extraFields` (", "-prefixed members).
std::string spider(const std::string& attackJson, const std::string& extraFields = "")
{
    return R"({ "monsters": [ {
        "id": "spider", "name": "Spider", "glyph": "S",
        "stats": { "hitPoints": 26, "armourClass": 14, "speed": 30,
                   "abilities": { "str": 14, "dex": 16, "con": 12, "int": 2, "wis": 11, "cha": 4 } },
        "attack": )" + attackJson + R"(,
        "detectionRadius": 7)" + extraFields + R"(
    } ] })";
}

TEST(DamageTypes, AMonsterAttackMayGiveItsDamageType)
{
    const ContentSet content =
        load("monsters.json", spider(R"({ "name": "Bite", "toHit": 5, "damage": "1d8+3", "damageType": "poison" })"));

    EXPECT_EQ(content.monsters.at(0).attack.damageType, DamageType::Poison);
}

TEST(DamageTypes, TheDamageTypeIsOptional)
{
    const ContentSet content = load("monsters.json", spider(R"({ "name": "Bite", "toHit": 5, "damage": "1d8+3" })"));

    EXPECT_FALSE(content.monsters.at(0).attack.damageType.has_value());
}

TEST(DamageTypes, AnUnknownDamageTypeIsRejected)
{
    const ContentError error = loadError(
        "monsters.json", spider(R"({ "name": "Bite", "toHit": 5, "damage": "1d8+3", "damageType": "venom" })"));

    EXPECT_EQ(error.file(), "monsters.json");
    EXPECT_EQ(error.field(), "monsters[0].attack.damageType");
    EXPECT_THAT(error.what(), HasSubstr("venom"));
}

TEST(DamageTypes, RangedAttacksAndSpellsHaveDamageTypesToo)
{
    const std::string bite = R"({ "name": "Bite", "toHit": 5, "damage": "1d8+3" })";
    const ContentSet content = load("monsters.json", spider(bite, R"(, "ai": "caster",
        "rangedAttack": { "name": "Web", "toHit": 5, "damage": "1d4", "range": 30, "damageType": "bludgeoning" },
        "spell": { "name": "Ray of Frost", "toHit": 5, "damage": "1d8", "range": 60, "damageType": "cold" })"));

    EXPECT_EQ(content.monsters.at(0).rangedAttack->damageType, DamageType::Bludgeoning);
    EXPECT_EQ(content.monsters.at(0).spell->damageType, DamageType::Cold);

    const ContentError error = loadError("monsters.json", spider(bite, R"(, "ai": "caster",
        "spell": { "name": "Ray", "toHit": 5, "damage": "1d8", "range": 60, "damageType": 3 })"));
    EXPECT_EQ(error.field(), "monsters[0].spell.damageType");
}

std::string dwarf(const std::string& traitEffects)
{
    return R"({ "races": [ { "id": "dwarf", "name": "Dwarf", "speed": 25, "abilityBonuses": { "con": 2 },
        "trait": { "id": "dwarvenResilience", "name": "Dwarven Resilience", "description": "Tough.")"
        + traitEffects + " } } ] }";
}

TEST(DamageTypes, ARacialTraitMayGiveResistances)
{
    const ContentSet content = load("races.json", dwarf(R"(, "resistances": ["poison", "fire"])"));

    EXPECT_THAT(content.races.at(0).trait.resistances, ElementsAre(DamageType::Poison, DamageType::Fire));
    EXPECT_TRUE(load("races.json", dwarf("")).races.at(0).trait.resistances.empty());
}

TEST(DamageTypes, AnUnknownResistanceIsRejected)
{
    const ContentError error = loadError("races.json", dwarf(R"(, "resistances": ["poison", "gravity"])"));

    EXPECT_EQ(error.field(), "races[0].trait.resistances[1]");
}

TEST(DamageTypes, ATraitMayRerollNaturalOnes)
{
    EXPECT_TRUE(load("races.json", dwarf(R"(, "rerollNaturalOnes": true)")).races.at(0).trait.rerollNaturalOnes);
    EXPECT_FALSE(load("races.json", dwarf("")).races.at(0).trait.rerollNaturalOnes);
    EXPECT_EQ(loadError("races.json", dwarf(R"(, "rerollNaturalOnes": "yes")")).field(),
        "races[0].trait.rerollNaturalOnes");
}

const MonsterDefinition& shippedMonster(const ContentSet& content, const std::string& id)
{
    const auto it = std::ranges::find(content.monsters, id, &MonsterDefinition::id);
    EXPECT_NE(it, content.monsters.end()) << id;
    return *it;
}

const RaceDefinition& shippedRace(const ContentSet& content, const std::string& id)
{
    const auto it = std::ranges::find(content.races, id, &RaceDefinition::id);
    EXPECT_NE(it, content.races.end()) << id;
    return *it;
}

TEST(DamageTypes, EveryShippedMonsterAttackHasADamageType)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());

    for (const MonsterDefinition& monster : content.monsters) {
        EXPECT_TRUE(monster.attack.damageType.has_value()) << monster.id;
        if (monster.rangedAttack) {
            EXPECT_TRUE(monster.rangedAttack->damageType.has_value()) << monster.id;
        }
        if (monster.spell) {
            EXPECT_TRUE(monster.spell->damageType.has_value()) << monster.id;
        }
    }
    EXPECT_EQ(shippedMonster(content, "giant_spider").attack.damageType, DamageType::Poison);
    EXPECT_EQ(shippedMonster(content, "goblin").attack.damageType, DamageType::Slashing);
}

TEST(DamageTypes, TheShippedDwarfResistsPoisonAndTheHalflingIsLucky)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());

    EXPECT_THAT(shippedRace(content, "dwarf").trait.resistances, ElementsAre(DamageType::Poison));
    EXPECT_TRUE(shippedRace(content, "halfling").trait.rerollNaturalOnes);
    EXPECT_FALSE(shippedRace(content, "human").trait.rerollNaturalOnes);
    EXPECT_TRUE(shippedRace(content, "human").trait.resistances.empty());
}

} // namespace
} // namespace dungeon::test
