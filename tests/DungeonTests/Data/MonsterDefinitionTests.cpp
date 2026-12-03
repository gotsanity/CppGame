// monsters.json: the monster definitions (name, glyph, stats, detection radius, wander interval).

#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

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
    "attack": { "name": "Scimitar", "toHit": 4, "damage": "1d6+2" },
    "detectionRadius": 6
})";

// A goblin whose "attack" object is `attackJson`.
std::string goblinWithAttack(const std::string& attackJson)
{
    return R"({ "monsters": [ {
        "id": "goblin", "name": "Goblin", "glyph": "g",
        "stats": { "hitPoints": 7, "armourClass": 15, "speed": 30,
                   "abilities": { "str": 8, "dex": 14, "con": 10, "int": 10, "wis": 8, "cha": 8 } },
        "attack": )" + attackJson + R"(,
        "detectionRadius": 6
    } ] })";
}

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

TEST(MonsterDefinitions, HaveAnAttackWithAToHitBonusAndDamageDice)
{
    const ContentSet content = loadMonsters(goblinWithAttack(R"({ "name": "Greataxe", "toHit": 5, "damage": "2d6+3" })"));

    const MonsterAttack& attack = content.monsters.at(0).attack;
    EXPECT_EQ(attack.name, "Greataxe");
    EXPECT_EQ(attack.toHit, 5);
    EXPECT_EQ(attack.damage, (DiceExpression{2, 6, 3}));
}

TEST(MonsterDefinitions, DamageDiceMayOmitTheCountAndModifierOrSubtract)
{
    EXPECT_EQ(loadMonsters(goblinWithAttack(R"({ "name": "Bite", "toHit": 0, "damage": "d4" })"))
                  .monsters.at(0).attack.damage,
        (DiceExpression{1, 4, 0}));
    EXPECT_EQ(loadMonsters(goblinWithAttack(R"({ "name": "Bite", "toHit": -1, "damage": "1d4-1" })"))
                  .monsters.at(0).attack.damage,
        (DiceExpression{1, 4, -1}));
}

TEST(MonsterDefinitions, BadDamageNotationIsNamedByField)
{
    const ContentError error = loadExpectingError(goblinWithAttack(R"({ "name": "Bite", "toHit": 4, "damage": "2x6" })"));

    EXPECT_EQ(error.field(), "monsters[0].attack.damage");
    EXPECT_THAT(error.what(), HasSubstr("dice"));
}

TEST(MonsterDefinitions, AnAttackIsRequired)
{
    const ContentError error = loadExpectingError(R"({ "monsters": [ {
        "id": "goblin", "name": "Goblin", "glyph": "g",
        "stats": { "hitPoints": 7, "armourClass": 15, "speed": 30,
                   "abilities": { "str": 8, "dex": 14, "con": 10, "int": 10, "wis": 8, "cha": 8 } },
        "detectionRadius": 6
    } ] })");

    EXPECT_EQ(error.field(), "monsters[0].attack");
    EXPECT_THAT(error.what(), HasSubstr("missing"));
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
        "attack": { "name": "Bite", "toHit": 0, "damage": "1d4" },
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

// The goblin with `extraFields` (", "-prefixed JSON members) added.
std::string goblinWith(const std::string& extraFields)
{
    std::string monster = goblin;
    monster.insert(monster.rfind('}'), ", " + extraFields);
    return R"({ "monsters": [ )" + monster + R"( ] })";
}

TEST(MonsterDefinitions, WithoutTheOptionalFieldsAMonsterIsAMeleeBruteOfCrOneEighth)
{
    const MonsterDefinition monster = loadMonsters(R"({ "monsters": [ )" + goblin + R"( ] })").monsters.at(0);

    EXPECT_EQ(monster.archetype, MonsterArchetype::Brute);
    EXPECT_FALSE(monster.cowardly);
    EXPECT_EQ(monster.challengeRating, ChallengeRating{1});
    EXPECT_FALSE(monster.rangedAttack);
    EXPECT_FALSE(monster.spell);
    EXPECT_EQ(monster.attack.range, 1);
}

TEST(MonsterDefinitions, ChallengeRatingsMayBeFractionsOrWholeNumbers)
{
    const auto crOf = [](const std::string& cr) {
        return loadMonsters(goblinWith(R"("cr": )" + cr)).monsters.at(0).challengeRating;
    };

    EXPECT_EQ(crOf(R"("1/8")"), ChallengeRating{1});
    EXPECT_EQ(crOf(R"("1/4")"), ChallengeRating{2});
    EXPECT_EQ(crOf(R"("1/2")"), ChallengeRating{4});
    EXPECT_EQ(crOf(R"("3")"), ChallengeRating{24});
    EXPECT_EQ(crOf("2"), ChallengeRating{16});
    EXPECT_EQ(crOf("0"), ChallengeRating{0});
}

TEST(MonsterDefinitions, AnUnknownChallengeRatingIsNamedByField)
{
    const ContentError error = loadExpectingError(goblinWith(R"("cr": "1/3")"));

    EXPECT_EQ(error.field(), "monsters[0].cr");
    EXPECT_THAT(error.what(), HasSubstr("challenge rating"));
}

TEST(MonsterDefinitions, ARangedAttackGivesItsRangeInFeet)
{
    const MonsterDefinition monster = loadMonsters(goblinWith(
        R"("ai": "skirmisher", "rangedAttack": { "name": "Shortbow", "toHit": 4, "damage": "1d6+2", "range": 80 })"))
                                          .monsters.at(0);

    EXPECT_EQ(monster.archetype, MonsterArchetype::Skirmisher);
    ASSERT_TRUE(monster.rangedAttack);
    EXPECT_EQ(monster.rangedAttack->name, "Shortbow");
    EXPECT_EQ(monster.rangedAttack->toHit, 4);
    EXPECT_EQ(monster.rangedAttack->damage, (DiceExpression{1, 6, 2}));
    EXPECT_EQ(monster.rangedAttack->range, 16); // squares
}

TEST(MonsterDefinitions, ACasterHasASpell)
{
    const MonsterDefinition monster = loadMonsters(goblinWith(
        R"("ai": "caster", "cowardly": true, "spell": { "name": "Fire Bolt", "toHit": 5, "damage": "1d10", "range": 120 })"))
                                          .monsters.at(0);

    EXPECT_EQ(monster.archetype, MonsterArchetype::Caster);
    EXPECT_TRUE(monster.cowardly);
    ASSERT_TRUE(monster.spell);
    EXPECT_EQ(monster.spell->range, 24);
}

TEST(MonsterDefinitions, ASkirmisherNeedsARangedAttack)
{
    const ContentError error = loadExpectingError(goblinWith(R"("ai": "skirmisher")"));

    EXPECT_EQ(error.field(), "monsters[0].rangedAttack");
    EXPECT_THAT(error.what(), HasSubstr("skirmisher"));
}

TEST(MonsterDefinitions, ACasterNeedsASpell)
{
    const ContentError error = loadExpectingError(goblinWith(R"("ai": "caster")"));

    EXPECT_EQ(error.field(), "monsters[0].spell");
}

TEST(MonsterDefinitions, AnUnknownAiIsRejected)
{
    const ContentError error = loadExpectingError(goblinWith(R"("ai": "berserker")"));

    EXPECT_EQ(error.field(), "monsters[0].ai");
}

TEST(MonsterDefinitions, ARangeMustBeAMultipleOfFiveFeetAndAtLeastTen)
{
    const ContentError error = loadExpectingError(goblinWith(
        R"("rangedAttack": { "name": "Sling", "toHit": 4, "damage": "1d4", "range": 12 })"));

    EXPECT_EQ(error.field(), "monsters[0].rangedAttack.range");
}

TEST(MonsterDefinitions, CowardlyMustBeTrueOrFalse)
{
    const ContentError error = loadExpectingError(goblinWith(R"("cowardly": "yes")"));

    EXPECT_EQ(error.field(), "monsters[0].cowardly");
}

TEST(MonsterDefinitions, TheShippedRosterHasTheTwelveStartingMonstersInThreeTiers)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());

    std::map<std::string, const MonsterDefinition*> byId;
    for (const MonsterDefinition& monster : content.monsters) {
        byId[monster.id] = &monster;
    }
    const std::vector<std::string> roster{"rat", "kobold", "goblin", "skeleton", "orc", "zombie", "giant_spider",
        "gnoll", "ogre", "ghoul", "hobgoblin_captain", "cultist_mage"};
    for (const std::string& id : roster) {
        EXPECT_TRUE(byId.contains(id)) << id;
    }
    EXPECT_EQ(content.monsters.size(), roster.size());
    // Every archetype is represented, and at least one monster is cowardly.
    const auto any = [&](auto predicate) {
        return std::any_of(content.monsters.begin(), content.monsters.end(), predicate);
    };
    EXPECT_TRUE(any([](const MonsterDefinition& m) { return m.archetype == MonsterArchetype::Brute; }));
    EXPECT_TRUE(any([](const MonsterDefinition& m) { return m.archetype == MonsterArchetype::Skirmisher; }));
    EXPECT_TRUE(any([](const MonsterDefinition& m) { return m.archetype == MonsterArchetype::Caster; }));
    EXPECT_TRUE(any([](const MonsterDefinition& m) { return m.cowardly; }));
    // Depth 1 (CR <= 1/2) has something to spawn.
    EXPECT_TRUE(any([](const MonsterDefinition& m) { return m.challengeRating <= ChallengeRating{4}; }));
}

} // namespace
} // namespace dungeon::test
