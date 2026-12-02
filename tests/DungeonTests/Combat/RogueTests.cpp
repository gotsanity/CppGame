// Rogue class features (5e): Sneak Attack, Cunning Action and Expertise.

#include "Support/CombatTestSupport.h"
#include "Support/ItemTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;
using ::testing::Not;

std::string rogueItems()
{
    return itemsFile(R"j(
        { "id": "rapier", "name": "Rapier", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d8", "properties": ["finesse"] } },
        { "id": "shortsword", "name": "Shortsword", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d6", "properties": ["finesse", "light"] } },
        { "id": "mace", "name": "Mace", "glyph": ")", "kind": "weapon", "weapon": { "damage": "1d6" } },
        { "id": "shortbow", "name": "Shortbow", "glyph": "}", "kind": "weapon",
          "weapon": { "damage": "1d6", "properties": ["twoHanded"], "ranged": { "range": 80, "ammo": "arrow" } } },
        { "id": "arrow", "name": "Arrow", "glyph": "/", "kind": "misc", "stackable": true })j");
}

// STR 10, DEX 16 (+3), proficiency +2, 20 HP, AC 13, empty hands; a rogue at `level` with Sneak
// Attack (and Cunning Action from level 2).
PlayerCharacter rogue(int level = 1)
{
    PlayerCharacter hero = testHero();
    hero.abilities.strength = 10;
    hero.abilities.dexterity = 16;
    hero.unarmouredArmourClass = 10;
    hero.unarmed = Weapon{};
    hero.level = level;
    hero.className = "Rogue";
    hero.features.push_back(ClassFeature{1, "sneak_attack", "Sneak Attack"});
    if (level >= 2) {
        hero.features.push_back(ClassFeature{2, "cunning_action", "Cunning Action"});
    }
    return hero;
}

int slotOf(const Game& game, const std::string& name)
{
    const std::vector<InventorySlotView> pack = game.snapshot().inventory;
    for (std::size_t i = 0; i < pack.size(); ++i) {
        if (pack[i].name == name) {
            return static_cast<int>(i);
        }
    }
    ADD_FAILURE() << name << " is not in the pack";
    return -1;
}

void equip(Game& game, const std::string& id, const std::string& name, std::optional<EquipmentSlot> to = {})
{
    ASSERT_TRUE(game.giveItem(id));
    game.submit(EquipCommand{slotOf(game, name), to});
}

// `character` with `weaponId` (named `weaponName`) in hand, `gap` empty squares west of a 40 HP,
// AC 12 goblin. With detectionRadius 0 it never notices you on its own.
StagedFight goblinFight(const PlayerCharacter& character, const std::string& weaponId,
    const std::string& weaponName, int detectionRadius = 0, int gap = 0)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.detectionRadius = detectionRadius;
    goblin.hitPoints = 40;
    const std::string row = "#@" + std::string(static_cast<std::size_t>(gap), '.') + "g...#";
    StagedFight fight = makeStagedFight({
        std::string(row.size(), '#'),
        row,
        "#>" + std::string(row.size() - 3, '.') + "#",
        std::string(row.size(), '#'),
    }, goblin.json(), withItems(rogueItems()));
    fight.game.setPlayerCharacter(character);
    if (!weaponId.empty()) {
        equip(fight.game, weaponId, weaponName);
    }
    return fight;
}

int goblinHitPoints(const Game& game)
{
    return game.snapshot().monsters.at(0).hitPoints;
}

// Attacks the unaware goblin from exploration: you win initiative (20 vs 1), then roll the two
// advantage d20s `high` and `low`.
void ambush(StagedFight& fight, int high = 15, int low = 3)
{
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.dice.forceD20(high);
    fight.dice.forceD20(low);
    fight.game.submit(AttackCommand{});
}

bool sneakAttackLogged(const Game& game)
{
    for (const std::string& line : game.messages()) {
        if (line.starts_with("Sneak Attack")) {
            return true;
        }
    }
    return false;
}

// --- Sneak Attack ------------------------------------------------------------------------------

TEST(SneakAttack, AFinesseHitWithAdvantageAddsSneakAttackDice)
{
    StagedFight fight = goblinFight(rogue(), "rapier", "Rapier");
    fight.dice.forceDie(8, 4); // rapier: 4 + 3
    fight.dice.forceDie(6, 5); // sneak attack: 5
    ambush(fight);

    EXPECT_THAT(fight.game.messages(),
        Contains("You attack the goblin: 15 + 5 = 20 vs AC 12, advantage (3 dropped), hit for 7 (1d8+3: 4 + 3)."));
    EXPECT_THAT(fight.game.messages(), Contains("Sneak Attack: +5 damage (1d6: 5)."));
    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 7 - 5);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(SneakAttack, ARangedHitWithAdvantageQualifiesToo)
{
    StagedFight fight = goblinFight(rogue(), "shortbow", "Shortbow", 0, 3);
    ASSERT_TRUE(fight.game.giveItem("arrow", 5));
    fight.dice.forceDie(6, 2); // shortbow: 2 + 3
    fight.dice.forceDie(6, 6); // sneak attack: 6
    ambush(fight);

    EXPECT_THAT(fight.game.messages(), Contains("Sneak Attack: +6 damage (1d6: 6)."));
    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 5 - 6);
}

TEST(SneakAttack, NotWithoutAdvantage)
{
    StagedFight fight = goblinFight(rogue(), "rapier", "Rapier", 6); // it spots you first
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.game.advanceTicks(1);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);

    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{});

    EXPECT_FALSE(sneakAttackLogged(fight.game));
    EXPECT_EQ(goblinHitPoints(fight.game), 33);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(SneakAttack, NotWithAWeaponThatIsNeitherFinesseNorRanged)
{
    StagedFight fight = goblinFight(rogue(), "mace", "Mace");
    fight.dice.forceDie(6, 4); // mace: 4 + 0 (STR 10)
    ambush(fight);

    EXPECT_FALSE(sneakAttackLogged(fight.game));
    EXPECT_EQ(goblinHitPoints(fight.game), 36);
}

TEST(SneakAttack, NotWithoutTheFeature)
{
    PlayerCharacter fighter = rogue();
    fighter.features.clear();
    StagedFight fight = goblinFight(fighter, "rapier", "Rapier");
    fight.dice.forceDie(8, 4);
    ambush(fight);

    EXPECT_FALSE(sneakAttackLogged(fight.game));
    EXPECT_EQ(goblinHitPoints(fight.game), 33);
}

TEST(SneakAttack, OnlyOncePerTurn)
{
    StagedFight fight = goblinFight(rogue(), "shortsword", "Shortsword");
    equip(fight.game, "shortsword", "Shortsword", EquipmentSlot::OffHand);
    fight.dice.forceDie(6, 1); // main hand: 1 + 3
    fight.dice.forceDie(6, 1); // sneak attack: 1
    ambush(fight);
    ASSERT_EQ(goblinHitPoints(fight.game), 40 - 4 - 1);

    // The goblin is still surprised, so the off-hand attack has advantage too, but no sneak attack.
    fight.dice.forceD20(15);
    fight.dice.forceD20(3);
    fight.dice.forceDie(6, 2); // off hand: 2 (no ability modifier)
    fight.game.submit(OffHandAttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("with your off-hand Shortsword: 15 + 5 = 20")));
    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 4 - 1 - 2);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

// ceil(level / 2) d6: 1d6 at level 1, 3d6 at level 5, and it keeps growing past 5.
struct SneakDiceCase {
    int level;
    std::string dice;
};

class SneakAttackScaling : public ::testing::TestWithParam<SneakDiceCase> {};

TEST_P(SneakAttackScaling, DiceGrowEveryOddLevel)
{
    StagedFight fight = goblinFight(rogue(GetParam().level), "rapier", "Rapier");
    ambush(fight);

    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("damage (" + GetParam().dice + ": ")));
}

INSTANTIATE_TEST_SUITE_P(SneakAttack, SneakAttackScaling,
    ::testing::Values(SneakDiceCase{1, "1d6"}, SneakDiceCase{2, "1d6"}, SneakDiceCase{3, "2d6"},
        SneakDiceCase{5, "3d6"}, SneakDiceCase{6, "3d6"}, SneakDiceCase{11, "6d6"}, SneakDiceCase{20, "10d6"}));

TEST(SneakAttack, ACriticalHitDoublesTheSneakAttackDice)
{
    StagedFight fight = goblinFight(rogue(3), "rapier", "Rapier");
    for (int i = 0; i < 4; ++i) {
        fight.dice.forceDie(6, 1);
    }
    ambush(fight, 20, 20);

    EXPECT_THAT(fight.game.messages(), Contains("Sneak Attack: +4 damage (4d6: 1 + 1 + 1 + 1)."));
}

} // namespace
} // namespace dungeon::test
