// Magic items: a +1/+2/+3 bonus (hard cap) and magic properties from properties.json, all shown
// in the item's name and description from the moment it is picked up, and all taking effect in
// combat (to hit, damage, AC, speed, resistances).

#include "Support/MagicItemTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;
using ::testing::Not;

// A hero with no natural armour (AC 10 + DEX 10 = 10), plain fists, STR 16 (+3), proficiency +2,
// 20 HP and speed 30: a melee weapon attack is d20 + 5.
PlayerCharacter plainHero()
{
    PlayerCharacter hero = testHero();
    hero.unarmouredArmourClass = 10;
    hero.unarmed = Weapon{};
    return hero;
}

// A goblin (AC 12, 30 HP, its claw +4 for 1d8 `damageType`) right next to you; nothing has
// started yet. The player is plainHero().
StagedFight magicFight(const std::string& damageType = {})
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.hitPoints = 30;
    goblin.damage = "1d8";
    goblin.damageType = damageType;
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, goblin.json(), withMagic());
    fight.game.setPlayerCharacter(plainHero());
    return fight;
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

// Gives the player `itemId` with `magic` (named `name` in the pack) and equips it.
void giveAndEquip(Game& game, const std::string& itemId, const ItemMagic& magic, const std::string& name)
{
    ASSERT_TRUE(game.giveItem(itemId, magic));
    game.submit(EquipCommand{slotOf(game, name)});
}

// Combat starts with you first (you roll 20, the goblin 1).
void startFight(StagedFight& fight)
{
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.game.advanceTicks(1);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);
}

int goblinHitPoints(const Game& game)
{
    return game.snapshot().monsters.at(0).hitPoints;
}

// --- Names and descriptions: no identification -------------------------------------------------

TEST(MagicItems, TheNameShowsTheBonusAndEveryProperty)
{
    StagedFight fight = magicFight();
    ASSERT_TRUE(fight.game.giveItem("longsword", ItemMagic{2, {"vampiric", "flaming"}}));

    const InventorySlotView slot = fight.game.snapshot().inventory.at(0);
    EXPECT_EQ(slot.name, "Longsword +2 (Flaming, Vampiric)");
    EXPECT_EQ(slot.description, "+2 to hit and damage; Flaming: +1d6 fire damage on a hit; "
                                "Vampiric: you regain 50% of the damage it deals");
}

TEST(MagicItems, ArmourAndAccessoriesDescribeTheirEffects)
{
    StagedFight fight = magicFight();
    ASSERT_TRUE(fight.game.giveItem("leather", ItemMagic{1, {"fireproof"}}));
    ASSERT_TRUE(fight.game.giveItem("cloak", ItemMagic{0, {"warding", "swift"}}));

    const std::vector<InventorySlotView> pack = fight.game.snapshot().inventory;
    EXPECT_EQ(pack.at(0).name, "Leather Armour +1 (Fireproof)");
    EXPECT_EQ(pack.at(0).description, "+1 AC; Fireproof: resistance to fire");
    EXPECT_EQ(pack.at(1).name, "Cloak (Swift, Warding)");
    EXPECT_EQ(pack.at(1).description, "Swift: +10 ft speed in combat; Warding: +1 AC");
}

TEST(MagicItems, AMundaneItemKeepsItsPlainNameAndNoDescription)
{
    StagedFight fight = magicFight();
    ASSERT_TRUE(fight.game.giveItem("longsword"));

    EXPECT_EQ(fight.game.snapshot().inventory.at(0).name, "Longsword");
    EXPECT_EQ(fight.game.snapshot().inventory.at(0).description, "");
}

TEST(MagicItems, PickingAnItemUpShowsItsPropertiesAtOnce)
{
    StagedFight fight = magicFight();
    const Position here = fight.game.snapshot().playerPosition;
    fight.game.placeItem("longsword", here, ItemMagic{1, {"flaming"}});
    EXPECT_EQ(fight.game.snapshot().items.at(0).name, "Longsword +1 (Flaming)");

    fight.game.submit(PickUpCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("You pick up the Longsword +1 (Flaming)."));
    EXPECT_THAT(fight.game.messages(),
        Contains("Longsword +1 (Flaming): +1 to hit and damage; Flaming: +1d6 fire damage on a hit."));
}

TEST(MagicItems, TheStatsPanelNamesEquippedMagicItemsInFull)
{
    StagedFight fight = magicFight();
    giveAndEquip(fight.game, "longsword", ItemMagic{3, {"flaming"}}, "Longsword +3 (Flaming)");

    EXPECT_EQ(fight.game.snapshot().stats.equipment.at(0).item, "Longsword +3 (Flaming)");
    EXPECT_THAT(fight.game.messages(), Contains("You equip the Longsword +3 (Flaming)."));
}

// --- The +3 cap and validation ------------------------------------------------------------------

TEST(MagicItems, TheBonusIsCappedAtPlusThree)
{
    StagedFight fight = magicFight();
    EXPECT_TRUE(fight.game.giveItem("longsword", ItemMagic{3, {}}));
    EXPECT_THROW(fight.game.giveItem("longsword", ItemMagic{4, {}}), std::invalid_argument);
    EXPECT_THROW(fight.game.placeItem("shield", fight.game.snapshot().playerPosition, ItemMagic{4, {}}),
        std::invalid_argument);
    EXPECT_THROW(fight.game.giveItem("longsword", ItemMagic{-1, {}}), std::invalid_argument);
}

TEST(MagicItems, OnlyWeaponsArmourAndShieldsTakeABonus)
{
    StagedFight fight = magicFight();
    EXPECT_THROW(fight.game.giveItem("cloak", ItemMagic{1, {}}), std::invalid_argument);
    EXPECT_THROW(fight.game.giveItem("ring", ItemMagic{2, {"warding"}}), std::invalid_argument);
}

TEST(MagicItems, APropertyOnlyGoesOnTheKindsItIsDefinedFor)
{
    StagedFight fight = magicFight();
    EXPECT_THROW(fight.game.giveItem("longsword", ItemMagic{0, {"warding"}}), std::invalid_argument);
    EXPECT_THROW(fight.game.giveItem("cloak", ItemMagic{0, {"flaming"}}), std::invalid_argument);
    EXPECT_THROW(fight.game.giveItem("longsword", ItemMagic{0, {"no-such-property"}}), std::invalid_argument);
    EXPECT_THROW(fight.game.giveItem("longsword", ItemMagic{0, {"flaming", "flaming"}}), std::invalid_argument);
}

TEST(MagicItems, ItemsWithDifferentMagicDoNotStack)
{
    StagedFight fight = magicFight();
    ASSERT_TRUE(fight.game.giveItem("darts", 3));
    ASSERT_TRUE(fight.game.giveItem("darts", ItemMagic{0, {"flaming"}}));
    ASSERT_TRUE(fight.game.giveItem("darts", ItemMagic{0, {"flaming"}}));
    ASSERT_TRUE(fight.game.giveItem("darts", ItemMagic{1, {"flaming"}}));
    ASSERT_TRUE(fight.game.giveItem("darts", 2));

    const std::vector<InventorySlotView> pack = fight.game.snapshot().inventory;
    ASSERT_EQ(pack.size(), 3u);
    EXPECT_EQ(pack[0].name, "Dart");
    EXPECT_EQ(pack[0].quantity, 5);
    EXPECT_EQ(pack[1].name, "Dart (Flaming)");
    EXPECT_EQ(pack[1].quantity, 2);
    EXPECT_EQ(pack[2].name, "Dart +1 (Flaming)");
    EXPECT_EQ(pack[2].quantity, 1);
}

// --- +N in combat --------------------------------------------------------------------------------

TEST(MagicItems, AWeaponsBonusAddsToHitAndToDamage)
{
    StagedFight fight = magicFight();
    giveAndEquip(fight.game, "longsword", ItemMagic{2, {}}, "Longsword +2");
    startFight(fight);
    fight.dice.forceD20(10);
    fight.dice.forceDie(8, 4);

    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("10 + 7 = 17 vs AC 12, hit for 9")));
    EXPECT_EQ(goblinHitPoints(fight.game), 21); // 4 + 3 (STR) + 2
}

TEST(MagicItems, MagicArmourAndShieldsAddTheirBonusToArmourClass)
{
    StagedFight fight = magicFight();
    EXPECT_EQ(fight.game.snapshot().stats.armourClass, 10);
    giveAndEquip(fight.game, "leather", ItemMagic{1, {}}, "Leather Armour +1");
    EXPECT_EQ(fight.game.snapshot().stats.armourClass, 12); // 11 + DEX 0 + 1
    giveAndEquip(fight.game, "shield", ItemMagic{3, {}}, "Shield +3");
    EXPECT_EQ(fight.game.snapshot().stats.armourClass, 17); // + 2 + 3
}

// --- Properties ------------------------------------------------------------------------------------

TEST(MagicItems, FlamingAddsFireDamageOnAHit)
{
    StagedFight fight = magicFight();
    giveAndEquip(fight.game, "longsword", ItemMagic{0, {"flaming"}}, "Longsword (Flaming)");
    startFight(fight);
    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.dice.forceDie(6, 5);

    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("Flaming: +5 fire damage (1d6: 5)."));
    EXPECT_EQ(goblinHitPoints(fight.game), 18); // 30 - (4 + 3) - 5
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(MagicItems, FlamingAddsFireDamageToEveryHitOfExtraAttack)
{
    StagedFight fight = magicFight();
    PlayerCharacter fighter = plainHero();
    fighter.level = 5;
    fighter.features.push_back({5, "extra_attack", "Extra Attack"});
    fight.game.setPlayerCharacter(fighter);
    giveAndEquip(fight.game, "longsword", ItemMagic{0, {"flaming"}}, "Longsword (Flaming)");
    startFight(fight);
    fight.dice.forceD20(15); // first strike
    fight.dice.forceDie(8, 4);
    fight.dice.forceDie(6, 5);
    fight.dice.forceD20(14); // second strike
    fight.dice.forceDie(8, 2);
    fight.dice.forceDie(6, 3);

    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("Flaming: +5 fire damage (1d6: 5)."));
    EXPECT_THAT(fight.game.messages(), Contains("Flaming: +3 fire damage (1d6: 3)."));
    EXPECT_EQ(goblinHitPoints(fight.game), 10); // 30 - (4 + 3 + 5) - (2 + 3 + 3)
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(MagicItems, FlamingDiceAreDoubledOnACritical)
{
    StagedFight fight = magicFight();
    giveAndEquip(fight.game, "longsword", ItemMagic{0, {"flaming"}}, "Longsword (Flaming)");
    startFight(fight);
    fight.dice.forceD20(20);
    fight.dice.forceDie(8, 4);
    fight.dice.forceDie(8, 4);
    fight.dice.forceDie(6, 5);
    fight.dice.forceDie(6, 2);

    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 12); // 30 - (4 + 4 + 3) - (5 + 2)
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(MagicItems, FlamingDoesNothingOnAMiss)
{
    StagedFight fight = magicFight();
    giveAndEquip(fight.game, "longsword", ItemMagic{0, {"flaming"}}, "Longsword (Flaming)");
    startFight(fight);
    fight.dice.forceD20(2);

    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Not(Contains(HasSubstr("Flaming:"))));
    EXPECT_EQ(goblinHitPoints(fight.game), 30);
}

TEST(MagicItems, VampiricHealsYouForHalfTheDamageDealt)
{
    StagedFight fight = magicFight();
    PlayerCharacter hurt = plainHero();
    hurt.hitPoints = 10;
    fight.game.setPlayerCharacter(hurt);
    giveAndEquip(fight.game, "longsword", ItemMagic{0, {"vampiric"}}, "Longsword (Vampiric)");
    startFight(fight);
    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 6);

    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 21);         // 6 + 3 = 9 damage
    EXPECT_EQ(fight.game.snapshot().stats.hp, 14);      // 9 / 2 = 4 back
    EXPECT_THAT(fight.game.messages(), Contains("Your weapon drinks the goblin's life: you regain 4 hit points."));
}

TEST(MagicItems, VampiricNeverHealsPastYourMaximum)
{
    StagedFight fight = magicFight();
    PlayerCharacter scratched = plainHero();
    scratched.hitPoints = 19;
    fight.game.setPlayerCharacter(scratched);
    giveAndEquip(fight.game, "longsword", ItemMagic{0, {"vampiric"}}, "Longsword (Vampiric)");
    startFight(fight);
    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 6);

    fight.game.submit(AttackCommand{});

    EXPECT_EQ(fight.game.snapshot().stats.hp, 20);
}

TEST(MagicItems, SwiftAddsTenFeetOfCombatMovement)
{
    StagedFight fight = magicFight();
    giveAndEquip(fight.game, "cloak", ItemMagic{0, {"swift"}}, "Cloak (Swift)");
    startFight(fight);

    EXPECT_EQ(fight.game.snapshot().combat->movementLeft, 8); // (30 + 10) / 5
}

TEST(MagicItems, WardingAddsToArmourClass)
{
    StagedFight fight = magicFight();
    giveAndEquip(fight.game, "ring", ItemMagic{0, {"warding"}}, "Ring (Warding)");
    giveAndEquip(fight.game, "amulet", ItemMagic{0, {"warding"}}, "Amulet (Warding)");

    EXPECT_EQ(fight.game.snapshot().stats.armourClass, 12); // 10 + 1 + 1
}

TEST(MagicItems, AnItemInThePackHasNoEffectUntilEquipped)
{
    StagedFight fight = magicFight();
    ASSERT_TRUE(fight.game.giveItem("ring", ItemMagic{0, {"warding"}}));

    EXPECT_EQ(fight.game.snapshot().stats.armourClass, 10);
}

TEST(MagicItems, FireproofGearHalvesFireDamage)
{
    StagedFight fight = magicFight("fire");
    giveAndEquip(fight.game, "cloak", ItemMagic{0, {"fireproof"}}, "Cloak (Fireproof)");
    startFight(fight);
    fight.dice.forceD20(18); // the goblin's claw: 18 + 4 hits AC 10
    fight.dice.forceDie(8, 7);

    fight.game.submit(EndTurnCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("You resist the fire damage (7 halved to 3)."));
    EXPECT_EQ(fight.game.snapshot().stats.hp, 17);
}

} // namespace
} // namespace dungeon::test
