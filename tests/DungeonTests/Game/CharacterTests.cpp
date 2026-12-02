// A character built from a class and a race (classes.json, races.json): racial bonuses and the
// level-1 numbers 5e derives from them. The scores here are given, as if already rolled.

#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

// STR 15, DEX 12, CON 14, INT 10, WIS 13, CHA 8 before racial bonuses.
const AbilityScores rolled{15, 12, 14, 10, 13, 8};

std::string itemIn(const PlayerStats& stats, const std::string& slot)
{
    for (const EquippedItem& item : stats.equipment) {
        if (item.slot == slot) {
            return item.item;
        }
    }
    return "(no slot)";
}

TEST(Character, ADwarfFighterHasLevelOneNumbersFrom5eRules)
{
    const Game game = makeGameWithCharacter({rolled, "fighter", "dwarf"});
    const PlayerStats stats = game.snapshot().stats;

    // Dwarf: CON 14 + 2 = 16 (+3). Fighter d10: 10 + 3 = 13 HP.
    EXPECT_EQ(stats.maxHp, 13);
    EXPECT_EQ(stats.hp, 13);
    // Chain mail 16 (heavy: DEX ignored) + shield 2.
    EXPECT_EQ(stats.armourClass, 18);
    EXPECT_EQ(stats.proficiencyBonus, 2);
    EXPECT_EQ(stats.level, 1);
    EXPECT_EQ(stats.className, "Fighter");
    EXPECT_EQ(stats.raceName, "Dwarf");
    EXPECT_EQ(stats.traitName, "Dwarven Resilience");
}

TEST(Character, RacialBonusesAreAddedToTheRolledScores)
{
    const AbilityScores human = makeGameWithCharacter({rolled, "fighter", "human"}).snapshot().stats.abilities;
    EXPECT_EQ(human.strength, 16);
    EXPECT_EQ(human.dexterity, 13);
    EXPECT_EQ(human.constitution, 15);
    EXPECT_EQ(human.intelligence, 11);
    EXPECT_EQ(human.wisdom, 14);
    EXPECT_EQ(human.charisma, 9);

    const AbilityScores elf = makeGameWithCharacter({rolled, "fighter", "elf"}).snapshot().stats.abilities;
    EXPECT_EQ(elf.strength, 15);
    EXPECT_EQ(elf.dexterity, 14);
    EXPECT_EQ(elf.intelligence, 11);
    EXPECT_EQ(elf.charisma, 8);
}

TEST(Character, LightArmourAddsTheWholeDexterityModifier)
{
    // Elf: DEX 12 + 2 = 14 (+2). Leather 11 + 2 = 13. Rogue d8 + CON 14 (+2) = 10 HP.
    const PlayerStats stats = makeGameWithCharacter({rolled, "rogue", "elf"}).snapshot().stats;
    EXPECT_EQ(stats.armourClass, 13);
    EXPECT_EQ(stats.maxHp, 10);
}

TEST(Character, MediumArmourCapsTheDexterityModifierAtTwo)
{
    // Halfling: DEX 16 + 2 = 18 (+4), capped at +2. Scale mail 14 + 2 + shield 2 = 18.
    const PlayerStats stats =
        makeGameWithCharacter({{10, 16, 10, 10, 10, 10}, "cleric", "halfling"}).snapshot().stats;
    EXPECT_EQ(stats.armourClass, 18);
    EXPECT_EQ(stats.maxHp, 8); // d8 + CON 10 (+0)
}

TEST(Character, WithoutArmourACIsTenPlusDexterity)
{
    // Human: DEX 12 + 1 = 13 (+1): AC 11. Wizard d6 + CON 15 (+2) = 8 HP.
    const PlayerStats stats = makeGameWithCharacter({rolled, "wizard", "human"}).snapshot().stats;
    EXPECT_EQ(stats.armourClass, 11);
    EXPECT_EQ(stats.maxHp, 8);
}

TEST(Character, HitPointsAreAtLeastOne)
{
    // Wizard d6 + CON 3 (-4) = 2; CON 1 would be -5: 6 - 5 = 1.
    EXPECT_EQ(makeGameWithCharacter({{10, 10, 3, 10, 10, 10}, "wizard", "elf"}).snapshot().stats.maxHp, 2);
    EXPECT_EQ(makeGameWithCharacter({{10, 10, 1, 10, 10, 10}, "wizard", "elf"}).snapshot().stats.maxHp, 1);
}

TEST(Character, StartingGearIsWornAndCarried)
{
    const Game game = makeGameWithCharacter({rolled, "fighter", "dwarf"});
    const PlayerStats stats = game.snapshot().stats;
    EXPECT_EQ(itemIn(stats, "Main hand"), "Longsword");
    EXPECT_EQ(itemIn(stats, "Off hand"), "Shield");
    EXPECT_EQ(itemIn(stats, "Armour"), "Chain mail");

    const PlayerCharacter& character = game.playerCharacter();
    EXPECT_EQ(character.weapon.damage, (DiceExpression{1, 8, 0}));
    EXPECT_EQ(character.weapon.ability, Ability::Strength);
    EXPECT_EQ(character.pack, std::vector<std::string>{"Dungeoneer's pack"});
}

TEST(Character, TheClassGivesHitDieAndSavingThrowsAndTheRaceSpeed)
{
    const PlayerCharacter rogue = makeGameWithCharacter({rolled, "rogue", "halfling"}).playerCharacter();
    EXPECT_EQ(rogue.hitDie, 8);
    EXPECT_EQ(rogue.savingThrowProficiencies, (std::vector<Ability>{Ability::Dexterity, Ability::Intelligence}));
    EXPECT_EQ(rogue.speed, 25);
    EXPECT_EQ(rogue.weapon.ability, Ability::Dexterity);
}

TEST(Character, AGameWithACharacterStartsExploring)
{
    const Snapshot snapshot = makeGameWithCharacter({rolled, "fighter", "dwarf"}).snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    EXPECT_FALSE(snapshot.creation.has_value());
}

TEST(Character, AnUnknownClassOrRaceIsRejected)
{
    EXPECT_THROW(makeGameWithCharacter({rolled, "bard", "dwarf"}), std::invalid_argument);
    EXPECT_THROW(makeGameWithCharacter({rolled, "fighter", "gnome"}), std::invalid_argument);
}

TEST(Character, TheShippedDataHasFourClassesAndFourRaces)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());
    ASSERT_EQ(content.classes.size(), 4u);
    ASSERT_EQ(content.races.size(), 4u);
    for (const char* id : {"fighter", "rogue", "wizard", "cleric"}) {
        for (const char* race : {"human", "dwarf", "elf", "halfling"}) {
            EXPECT_NO_THROW(Game(std::make_unique<SeededRandom>(1), content, CharacterChoice{rolled, id, race}))
                << id << " " << race;
        }
    }
}

TEST(Character, TheShippedElfHasKeenSenses)
{
    Game game{std::make_unique<SeededRandom>(1), loadContentDirectory(shippedGameDataDirectory()),
        CharacterChoice{rolled, "wizard", "elf"}};
    EXPECT_EQ(game.snapshot().stats.traitName, "Keen Senses");
    EXPECT_EQ(game.playerRevealRadius(), 5);
    EXPECT_EQ(game.playerCharacter().trait.detectionRangeBonus, 2);
    EXPECT_TRUE(game.playerCharacter().trait.surprisesUnreadyFoes);
}

} // namespace
} // namespace dungeon::test
