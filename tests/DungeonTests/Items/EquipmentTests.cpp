// Equipment (5e): slots for main hand, off hand, armour, cloak, amulet and two rings, with
// validity checks; AC from armour categories and shields; weapon properties in attack resolution.

#include "Support/ItemTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;

// Small items.json with one item per weapon property and armour category.
std::string gearItems()
{
    return itemsFile(R"j(
        { "id": "longsword", "name": "Longsword", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d8", "damageType": "slashing", "versatile": "1d10" } },
        { "id": "mace", "name": "Mace", "glyph": ")", "kind": "weapon", "weapon": { "damage": "1d6" } },
        { "id": "rapier", "name": "Rapier", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d8", "properties": ["finesse"] } },
        { "id": "shortsword", "name": "Shortsword", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d6", "properties": ["finesse", "light"] } },
        { "id": "handaxe", "name": "Handaxe", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d6", "properties": ["light"] } },
        { "id": "greatsword", "name": "Greatsword", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "2d6", "properties": ["heavy", "twoHanded"] } },
        { "id": "glaive", "name": "Glaive", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d10", "properties": ["heavy", "reach", "twoHanded"] } },
        { "id": "shortbow", "name": "Shortbow", "glyph": "}", "kind": "weapon",
          "weapon": { "damage": "1d6", "properties": ["twoHanded"], "ranged": { "range": 80, "ammo": "arrow" } } },
        { "id": "arrow", "name": "Arrow", "glyph": "/", "kind": "misc", "stackable": true },
        { "id": "leather", "name": "Leather Armour", "glyph": "[", "kind": "armour",
          "armour": { "category": "light", "baseArmourClass": 11 } },
        { "id": "scale", "name": "Scale Mail", "glyph": "[", "kind": "armour",
          "armour": { "category": "medium", "baseArmourClass": 14 } },
        { "id": "chain", "name": "Chain Mail", "glyph": "[", "kind": "armour",
          "armour": { "category": "heavy", "baseArmourClass": 16 } },
        { "id": "shield", "name": "Shield", "glyph": "[", "kind": "shield",
          "armour": { "category": "shield", "armourClassBonus": 2 } },
        { "id": "cloak", "name": "Cloak", "glyph": "(", "kind": "cloak" },
        { "id": "amulet", "name": "Amulet", "glyph": "\"", "kind": "amulet" },
        { "id": "ring", "name": "Ring", "glyph": "=", "kind": "ring" },
        )j" + healingPotionJson());
}

// A hero with no natural armour (AC 10 + DEX) and plain fists: STR 16 (+3), DEX `dexterity`.
PlayerCharacter plainHero(int dexterity = 10)
{
    PlayerCharacter hero = testHero();
    hero.abilities.dexterity = dexterity;
    hero.unarmouredArmourClass = 10;
    hero.unarmed = Weapon{};
    return hero;
}

// A goblin (AC 12, 30 HP) `gap` empty squares east of you; nothing has started yet.
StagedFight gearFight(int gap = 0)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.hitPoints = 30;
    std::string row = "#@" + std::string(static_cast<std::size_t>(gap), '.') + "g...#";
    return makeStagedFight({
        std::string(row.size(), '#'),
        row,
        "#>" + std::string(row.size() - 3, '.') + "#",
        std::string(row.size(), '#'),
    }, goblin.json(), withItems(gearItems()));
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

// Gives the player item `id` (named `name`) and equips it, in `to` if given.
void giveAndEquip(Game& game, const std::string& id, const std::string& name,
    std::optional<EquipmentSlot> to = std::nullopt)
{
    ASSERT_TRUE(game.giveItem(id));
    game.submit(EquipCommand{slotOf(game, name), to});
}

std::string itemIn(const Game& game, EquipmentSlot slot)
{
    return game.snapshot().stats.equipment.at(static_cast<std::size_t>(slot)).item;
}

int armourClass(const Game& game)
{
    return game.snapshot().stats.armourClass;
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

// --- Slots -------------------------------------------------------------------------------------

TEST(Equipment, TheStatsPanelListsEverySlotInOrder)
{
    StagedFight fight = gearFight();
    std::vector<std::string> slots;
    for (const EquippedItem& item : fight.game.snapshot().stats.equipment) {
        slots.push_back(item.slot);
    }
    EXPECT_EQ(slots, (std::vector<std::string>{"Main hand", "Off hand", "Armour", "Cloak", "Amulet", "Ring", "Ring"}));
}

TEST(Equipment, EquippingMovesAnItemFromThePackToItsSlotAndUnequippingMovesItBack)
{
    StagedFight fight = gearFight();
    giveAndEquip(fight.game, "longsword", "Longsword");

    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "Longsword");
    EXPECT_TRUE(fight.game.snapshot().inventory.empty());
    EXPECT_THAT(fight.game.messages(), Contains("You equip the Longsword."));

    fight.game.submit(UnequipCommand{EquipmentSlot::MainHand});
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "");
    ASSERT_EQ(fight.game.snapshot().inventory.size(), 1u);
    EXPECT_EQ(fight.game.snapshot().inventory[0].name, "Longsword");
}

TEST(Equipment, EachKindGoesInItsOwnSlot)
{
    StagedFight fight = gearFight();
    giveAndEquip(fight.game, "longsword", "Longsword");
    giveAndEquip(fight.game, "shield", "Shield");
    giveAndEquip(fight.game, "leather", "Leather Armour");
    giveAndEquip(fight.game, "cloak", "Cloak");
    giveAndEquip(fight.game, "amulet", "Amulet");
    giveAndEquip(fight.game, "ring", "Ring");
    giveAndEquip(fight.game, "ring", "Ring");

    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "Longsword");
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::OffHand), "Shield");
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::Armour), "Leather Armour");
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::Cloak), "Cloak");
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::Amulet), "Amulet");
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::Ring1), "Ring");
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::Ring2), "Ring");
    EXPECT_TRUE(fight.game.snapshot().inventory.empty());
}

TEST(Equipment, EquippingIntoATakenSlotPutsTheOldItemInThePack)
{
    StagedFight fight = gearFight();
    giveAndEquip(fight.game, "longsword", "Longsword");
    giveAndEquip(fight.game, "mace", "Mace");

    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "Mace");
    ASSERT_EQ(fight.game.snapshot().inventory.size(), 1u);
    EXPECT_EQ(fight.game.snapshot().inventory[0].name, "Longsword");
    EXPECT_THAT(fight.game.messages(), Contains("You equip the Mace in place of the Longsword."));
}

TEST(Equipment, ItemsThatAreNotGearCannotBeEquippedOrGoInTheWrongSlot)
{
    StagedFight fight = gearFight();
    ASSERT_TRUE(fight.game.giveItem("potion"));
    EXPECT_FALSE(fight.game.snapshot().inventory[0].equippable);
    fight.game.submit(EquipCommand{0});
    EXPECT_THAT(fight.game.messages(), Contains("You can't equip the Potion of Healing."));

    giveAndEquip(fight.game, "cloak", "Cloak", EquipmentSlot::Amulet);
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::Amulet), "");
    EXPECT_THAT(fight.game.messages(), Contains("The Cloak doesn't go in the Amulet slot."));

    giveAndEquip(fight.game, "shield", "Shield", EquipmentSlot::MainHand);
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "");
}

TEST(Equipment, ATwoHandedWeaponNeedsTheOffHandEmpty)
{
    StagedFight fight = gearFight();
    giveAndEquip(fight.game, "shield", "Shield");
    giveAndEquip(fight.game, "greatsword", "Greatsword");
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "");
    EXPECT_THAT(fight.game.messages(), Contains("The Greatsword needs both hands: empty your off hand first."));

    fight.game.submit(UnequipCommand{EquipmentSlot::OffHand});
    fight.game.submit(EquipCommand{slotOf(fight.game, "Greatsword")});
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "Greatsword");

    fight.game.submit(EquipCommand{slotOf(fight.game, "Shield")});
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::OffHand), "");
    EXPECT_THAT(fight.game.messages(), Contains("Your Greatsword needs both hands."));
}

TEST(Equipment, OnlyALightMeleeWeaponGoesInTheOffHand)
{
    StagedFight fight = gearFight();
    giveAndEquip(fight.game, "rapier", "Rapier", EquipmentSlot::OffHand);
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::OffHand), "");
    EXPECT_THAT(fight.game.messages(), Contains("Only a light melee weapon can be held in the off hand."));

    giveAndEquip(fight.game, "shortsword", "Shortsword", EquipmentSlot::OffHand);
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::OffHand), "Shortsword");
}

TEST(Equipment, DroppingEquippedGearPutsItOnTheFloorAndEmptiesTheSlot)
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero());
    giveAndEquip(fight.game, "chain", "Chain Mail");
    ASSERT_EQ(armourClass(fight.game), 16);

    fight.game.submit(DropEquippedCommand{EquipmentSlot::Armour});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::Armour), "");
    EXPECT_EQ(snapshot.stats.armourClass, 10);
    ASSERT_EQ(snapshot.items.size(), 1u);
    EXPECT_EQ(snapshot.items[0].name, "Chain Mail");
    EXPECT_EQ(snapshot.items[0].position, snapshot.playerPosition);
    EXPECT_TRUE(snapshot.inventory.empty());
}

TEST(Equipment, UnequippingIsRefusedWhenThePackIsFull)
{
    StagedFight fight = gearFight();
    giveAndEquip(fight.game, "longsword", "Longsword");
    for (int i = 0; i < Inventory::capacity; ++i) {
        ASSERT_TRUE(fight.game.giveItem("mace"));
    }
    fight.game.submit(UnequipCommand{EquipmentSlot::MainHand});
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "Longsword");
    EXPECT_THAT(fight.game.messages(), Contains("Your pack is full: you keep the Longsword."));
}

TEST(Equipment, ArmourCannotBeChangedInAFightButWeaponsCan)
{
    StagedFight fight = gearFight();
    ASSERT_TRUE(fight.game.giveItem("leather"));
    ASSERT_TRUE(fight.game.giveItem("mace"));
    startFight(fight);

    fight.game.submit(EquipCommand{slotOf(fight.game, "Leather Armour")});
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::Armour), "");
    EXPECT_THAT(fight.game.messages(), Contains("You can't change armour in the middle of a fight."));

    fight.game.submit(EquipCommand{slotOf(fight.game, "Mace")});
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "Mace");
    EXPECT_TRUE(fight.game.snapshot().combat->actionAvailable);
}

// --- Armour class ------------------------------------------------------------------------------

TEST(ArmourClass, WithoutArmourItIsTenPlusDexterity)
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero(18)); // +4
    EXPECT_EQ(armourClass(fight.game), 14);
}

TEST(ArmourClass, LightArmourAddsTheWholeDexterityModifier)
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero(18)); // +4
    giveAndEquip(fight.game, "leather", "Leather Armour");
    EXPECT_EQ(armourClass(fight.game), 15); // 11 + 4
}

TEST(ArmourClass, MediumArmourCapsTheDexterityModifierAtTwo)
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero(18)); // +4, capped at +2
    giveAndEquip(fight.game, "scale", "Scale Mail");
    EXPECT_EQ(armourClass(fight.game), 16); // 14 + 2

    fight.game.setPlayerCharacter(plainHero(8)); // -1 still counts
    giveAndEquip(fight.game, "scale", "Scale Mail");
    EXPECT_EQ(armourClass(fight.game), 13);
}

TEST(ArmourClass, HeavyArmourIgnoresDexterity)
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero(18));
    giveAndEquip(fight.game, "chain", "Chain Mail");
    EXPECT_EQ(armourClass(fight.game), 16);

    fight.game.setPlayerCharacter(plainHero(6)); // -2 doesn't count either
    giveAndEquip(fight.game, "chain", "Chain Mail");
    EXPECT_EQ(armourClass(fight.game), 16);
}

TEST(ArmourClass, AShieldAddsTwo)
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero(12)); // +1
    giveAndEquip(fight.game, "shield", "Shield");
    EXPECT_EQ(armourClass(fight.game), 13); // 10 + 1 + 2
    giveAndEquip(fight.game, "chain", "Chain Mail");
    EXPECT_EQ(armourClass(fight.game), 18); // 16 + 2

    fight.game.submit(UnequipCommand{EquipmentSlot::OffHand});
    EXPECT_EQ(armourClass(fight.game), 16);
}

TEST(ArmourClass, MonstersAttackAgainstTheArmouredAC)
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero());
    giveAndEquip(fight.game, "chain", "Chain Mail");
    startFight(fight);
    fight.dice.forceD20(11); // the goblin: 11 + 4 = 15 vs AC 16
    fight.game.submit(EndTurnCommand{});
    EXPECT_THAT(fight.game.messages(), Contains("The goblin attacks you: 11 + 4 = 15 vs AC 16, miss."));
}

// --- Weapon properties -------------------------------------------------------------------------

TEST(WeaponProperties, AWeaponUsesStrengthAndItsOwnDice)
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero(18)); // STR +3, DEX +4: a mace still uses STR
    giveAndEquip(fight.game, "mace", "Mace");
    startFight(fight);

    fight.dice.forceD20(10);
    fight.dice.forceDie(6, 4);
    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("You attack the goblin: 10 + 5 = 15 vs AC 12, hit for 7 (1d6+3: 4 + 3)."));
}

TEST(WeaponProperties, FinesseUsesTheBetterOfStrengthAndDexterity)
{
    StagedFight dexterous = gearFight();
    dexterous.game.setPlayerCharacter(plainHero(18)); // DEX +4 beats STR +3
    giveAndEquip(dexterous.game, "rapier", "Rapier");
    startFight(dexterous);
    dexterous.dice.forceD20(10);
    dexterous.dice.forceDie(8, 5);
    dexterous.game.submit(AttackCommand{});
    EXPECT_THAT(dexterous.game.messages(), Contains("You attack the goblin: 10 + 6 = 16 vs AC 12, hit for 9 (1d8+4: 5 + 4)."));

    StagedFight strong = gearFight();
    strong.game.setPlayerCharacter(plainHero(8)); // STR +3 beats DEX -1
    giveAndEquip(strong.game, "rapier", "Rapier");
    startFight(strong);
    strong.dice.forceD20(10);
    strong.dice.forceDie(8, 5);
    strong.game.submit(AttackCommand{});
    EXPECT_THAT(strong.game.messages(), Contains("You attack the goblin: 10 + 5 = 15 vs AC 12, hit for 8 (1d8+3: 5 + 3)."));
}

TEST(WeaponProperties, VersatileUsesTheLargerDieWhileTheOffHandIsEmpty)
{
    StagedFight twoHands = gearFight();
    twoHands.game.setPlayerCharacter(plainHero());
    giveAndEquip(twoHands.game, "longsword", "Longsword");
    startFight(twoHands);
    twoHands.dice.forceD20(10);
    twoHands.dice.forceDie(10, 10);
    twoHands.game.submit(AttackCommand{});
    EXPECT_THAT(twoHands.game.messages(), Contains(HasSubstr("hit for 13 (1d10+3: 10 + 3).")));

    StagedFight withShield = gearFight();
    withShield.game.setPlayerCharacter(plainHero());
    giveAndEquip(withShield.game, "longsword", "Longsword");
    giveAndEquip(withShield.game, "shield", "Shield");
    startFight(withShield);
    withShield.dice.forceD20(10);
    withShield.dice.forceDie(8, 8);
    withShield.game.submit(AttackCommand{});
    EXPECT_THAT(withShield.game.messages(), Contains(HasSubstr("hit for 11 (1d8+3: 8 + 3).")));
    EXPECT_EQ(withShield.dice.pending(), 0u);
}

TEST(WeaponProperties, ReachAttacksTwoSquaresAway)
{
    StagedFight shortArms = gearFight(1); // the goblin is 2 squares east
    shortArms.game.setPlayerCharacter(plainHero());
    giveAndEquip(shortArms.game, "longsword", "Longsword");
    startFight(shortArms);
    shortArms.game.submit(AttackCommand{});
    EXPECT_THAT(shortArms.game.messages(), Contains("There is nothing in reach to attack."));
    EXPECT_TRUE(shortArms.game.snapshot().combat->actionAvailable);

    StagedFight glaive = gearFight(1);
    glaive.game.setPlayerCharacter(plainHero());
    giveAndEquip(glaive.game, "glaive", "Glaive");
    startFight(glaive);
    glaive.dice.forceD20(10);
    glaive.dice.forceDie(10, 6);
    glaive.game.submit(AttackCommand{});
    EXPECT_EQ(goblinHitPoints(glaive.game), 21); // 6 + 3
}

TEST(WeaponProperties, HeavyWeaponsAttackWithDisadvantageInSmallHands)
{
    StagedFight fight = gearFight();
    PlayerCharacter halfling = plainHero();
    halfling.small = true;
    fight.game.setPlayerCharacter(halfling);
    giveAndEquip(fight.game, "greatsword", "Greatsword");
    startFight(fight);

    fight.dice.forceD20(18);
    fight.dice.forceD20(4); // the lower counts: 4 + 5 = 9 vs AC 12
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(fight.dice.pending(), 0u);
    EXPECT_THAT(fight.game.messages(),
        Contains("You attack the goblin: 4 + 5 = 9 vs AC 12, disadvantage (18 dropped), miss."));
}

TEST(WeaponProperties, HeavyWeaponsAreFineInMediumHands)
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero());
    giveAndEquip(fight.game, "greatsword", "Greatsword");
    startFight(fight);

    fight.dice.forceD20(18);
    fight.dice.forceDie(6, 2);
    fight.dice.forceDie(6, 3);
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(fight.dice.pending(), 0u);
    EXPECT_THAT(fight.game.messages(), Contains("You attack the goblin: 18 + 5 = 23 vs AC 12, hit for 8 (2d6+3: 2 + 3 + 3)."));
}

TEST(WeaponProperties, ARangedWeaponShootsFromAfarWithDexterityAndUsesUpAmmo)
{
    StagedFight fight = gearFight(3); // the goblin is 4 squares east
    fight.game.setPlayerCharacter(plainHero(14)); // DEX +2
    giveAndEquip(fight.game, "shortbow", "Shortbow");
    ASSERT_TRUE(fight.game.giveItem("arrow", 3));
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "Shortbow (3)");
    startFight(fight);

    fight.dice.forceD20(10);
    fight.dice.forceDie(6, 5);
    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(),
        Contains("You shoot the goblin with your Shortbow: 10 + 4 = 14 vs AC 12, hit for 7 (1d6+2: 5 + 2)."));
    EXPECT_EQ(slotNamed(fight.game.snapshot(), "Arrow")->quantity, 2);
    EXPECT_EQ(itemIn(fight.game, EquipmentSlot::MainHand), "Shortbow (2)");
}

TEST(WeaponProperties, WithoutAmmoARangedWeaponCannotShoot)
{
    StagedFight fight = gearFight(3);
    fight.game.setPlayerCharacter(plainHero());
    giveAndEquip(fight.game, "shortbow", "Shortbow");
    startFight(fight);

    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("You have no Arrow left for your Shortbow."));
    EXPECT_TRUE(fight.game.snapshot().combat->actionAvailable);
    EXPECT_EQ(goblinHitPoints(fight.game), 30);
}

// --- Two-weapon fighting (light) ---------------------------------------------------------------

// You dual-wield a shortsword (main) and a handaxe (off hand), STR +3, next to the goblin.
StagedFight dualWieldingFight()
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero());
    giveAndEquip(fight.game, "shortsword", "Shortsword");
    giveAndEquip(fight.game, "handaxe", "Handaxe", EquipmentSlot::OffHand);
    return fight;
}

TEST(TwoWeaponFighting, AfterAttackingTheOffHandLightWeaponAttacksAsABonusActionWithoutTheModifierToDamage)
{
    StagedFight fight = dualWieldingFight();
    startFight(fight);
    fight.dice.forceD20(10);
    fight.dice.forceDie(6, 4);
    fight.game.submit(AttackCommand{});
    ASSERT_EQ(goblinHitPoints(fight.game), 23); // 4 + 3

    fight.dice.forceD20(10);
    fight.dice.forceDie(6, 4);
    fight.game.submit(OffHandAttackCommand{});

    EXPECT_THAT(fight.game.messages(),
        Contains("You attack the goblin with your off-hand Handaxe: 10 + 5 = 15 vs AC 12, hit for 4 (1d6: 4)."));
    EXPECT_EQ(goblinHitPoints(fight.game), 19);
    EXPECT_FALSE(fight.game.snapshot().combat->bonusActionAvailable);
}

TEST(TwoWeaponFighting, TheOffHandAttackNeedsTheAttackActionFirst)
{
    StagedFight fight = dualWieldingFight();
    startFight(fight);
    fight.game.submit(OffHandAttackCommand{});
    EXPECT_THAT(fight.game.messages(), Contains("Attack with your main hand first; then your off hand can follow up."));
    EXPECT_TRUE(fight.game.snapshot().combat->bonusActionAvailable);
}

TEST(TwoWeaponFighting, TheOffHandAttackNeedsALightWeaponInEachHand)
{
    StagedFight fight = gearFight();
    fight.game.setPlayerCharacter(plainHero());
    giveAndEquip(fight.game, "longsword", "Longsword");
    giveAndEquip(fight.game, "handaxe", "Handaxe", EquipmentSlot::OffHand);
    startFight(fight);
    fight.game.submit(AttackCommand{});
    fight.game.submit(OffHandAttackCommand{});
    EXPECT_THAT(fight.game.messages(),
        Contains("You need a light melee weapon in each hand to attack with your off hand."));
    EXPECT_TRUE(fight.game.snapshot().combat->bonusActionAvailable);
}

// --- Starting gear -----------------------------------------------------------------------------

TEST(StartingGear, EveryShippedClassStartsWithItsGearEquippedFromItemsJson)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());
    const AbilityScores rolled{15, 14, 13, 12, 10, 8};
    for (const char* id : {"fighter", "rogue", "wizard", "cleric"}) {
        const Game game{std::make_unique<SeededRandom>(1), content, CharacterChoice{rolled, id, "human"}};
        EXPECT_NE(game.snapshot().stats.equipment[0].item, "") << id;
        EXPECT_FALSE(game.snapshot().inventory.empty()) << id;
    }
    const Game fighter{std::make_unique<SeededRandom>(1), content, CharacterChoice{rolled, "fighter", "human"}};
    EXPECT_EQ(fighter.snapshot().stats.armourClass, 18); // chain mail 16 + shield 2
    EXPECT_NE(slotNamed(fighter.snapshot(), "Crossbow Bolt"), nullptr);
    EXPECT_EQ(slotNamed(fighter.snapshot(), "Crossbow Bolt")->quantity, 20);
}

} // namespace
} // namespace dungeon::test
