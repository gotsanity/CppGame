// The Wizard (spec stories 9, 72, 78): a spellbook of starting spells from classes.json, spell
// scrolls copied into it (permanently, using the scroll up), the spellbook gating what can be
// cast, and Arcane Recovery on a short rest.
//
// The wizard comes from the `spells` fixture (Support/SpellTestSupport.h): it starts knowing
// Fire Bolt and Magic Missile, has Arcane Recovery, and its slot table is 2 / 3 / 4+2.

#include "Support/SpellTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::Not;

// You at (1,1), a goblin three squares east at (4,1).
const std::vector<std::string> goblinAcrossTheRoom{
    "##########",
    "#@..g....#",
    "#>.......#",
    "##########",
};

// No monsters: a short rest is allowed.
const std::vector<std::string> quietRoom{
    "#######",
    "#@...>#",
    "#.....#",
    "#######",
};

StagedFight wizardFacingGoblin()
{
    return casterFight(goblinAcrossTheRoom, sittingTarget().json(), "wizard");
}

StagedFight wizardAtRest(const StagedOptions& options = spellOptions())
{
    StagedFight fight = makeStagedFight(quietRoom, sittingTarget().json(), options);
    fight.game.createCharacter({casterRolls, "wizard", "human"});
    return fight;
}

int inventoryCount(const Snapshot& snapshot, const std::string& name)
{
    int count = 0;
    for (const InventorySlotView& slot : snapshot.inventory) {
        if (slot.name == name) {
            count += slot.quantity;
        }
    }
    return count;
}

// Uses up `count` slots of `level` (as casting would), through the character seam.
void spendSlots(Game& game, int level, int count)
{
    PlayerCharacter wizard = game.playerCharacter();
    ASSERT_TRUE(wizard.resources.spend("spell_slot_" + std::to_string(level), count));
    game.setPlayerCharacter(wizard);
}

// --- The spellbook ---------------------------------------------------------------------------

TEST(Spellbook, AWizardStartsWithItsClassesStartingSpells)
{
    StagedFight fight = wizardFacingGoblin();
    const Snapshot snapshot = fight.game.snapshot();

    EXPECT_THAT(fight.game.playerCharacter().knownSpells, ElementsAre("fire_bolt", "magic_missile"));
    EXPECT_THAT(menuSpells(snapshot), ElementsAre("fire_bolt", "magic_missile"));
    ASSERT_TRUE(snapshot.spellcasting.has_value());
    EXPECT_TRUE(snapshot.spellcasting->spellbook);
}

TEST(Spellbook, AClericHasNoSpellbook)
{
    StagedFight fight = casterFight(goblinAcrossTheRoom, sittingTarget().json(), "cleric");
    EXPECT_TRUE(fight.game.playerCharacter().knownSpells.empty());
    EXPECT_FALSE(fight.game.snapshot().spellcasting->spellbook);
}

TEST(Spellbook, AnUnknownSpellCantBeCastUntilItIsCopiedFromAScroll)
{
    StagedFight fight = wizardFacingGoblin();
    ASSERT_TRUE(fight.game.giveItem("scroll-of-chromatic-orb"));

    fight.game.submit(CastSpellCommand{"chromatic_orb"});
    EXPECT_TRUE(logHas(fight.game, "You can't cast Chromatic Orb."));
    EXPECT_THAT(menuSpells(fight.game.snapshot()), Not(Contains("chromatic_orb")));

    fight.game.submit(UseItemCommand{0});
    EXPECT_TRUE(logHas(fight.game, "You copy Chromatic Orb into your spellbook."));
    EXPECT_THAT(menuSpells(fight.game.snapshot()), ElementsAre("fire_bolt", "magic_missile", "chromatic_orb"));
    EXPECT_EQ(inventoryCount(fight.game.snapshot(), "Scroll of Chromatic Orb"), 0); // used up

    startFightPlayerFirst(fight);
    fight.game.submit(CastSpellCommand{"chromatic_orb"});
    EXPECT_TRUE(logHas(fight.game, "You cast Chromatic Orb at the goblin with a 1st-level slot."));
}

TEST(Spellbook, ACopiedSpellStaysInTheSpellbookOnLaterFloors)
{
    StagedFight fight = wizardAtRest();
    ASSERT_TRUE(fight.game.giveItem("scroll-of-chromatic-orb"));
    fight.game.submit(UseItemCommand{0});

    fight.game.submit(MoveCommand{Direction::East});
    fight.game.advanceTicks(200);
    fight.game.submit(StopMovingCommand{});
    fight.game.submit(DescendCommand{});
    ASSERT_EQ(fight.game.snapshot().stats.depth, 2);
    EXPECT_THAT(menuSpells(fight.game.snapshot()), Contains("chromatic_orb"));
}

// --- Copying scrolls -----------------------------------------------------------------------------

TEST(Scrolls, CopyingUsesOneScrollOfAStack)
{
    StagedFight fight = wizardFacingGoblin();
    ASSERT_TRUE(fight.game.giveItem("scroll-of-chromatic-orb", 2));
    fight.game.submit(UseItemCommand{0});
    EXPECT_EQ(inventoryCount(fight.game.snapshot(), "Scroll of Chromatic Orb"), 1);
}

TEST(Scrolls, ASpellAlreadyInTheSpellbookIsNotCopiedAndTheScrollIsKept)
{
    StagedFight fight = wizardFacingGoblin();
    ASSERT_TRUE(fight.game.giveItem("scroll-of-magic-missile"));
    fight.game.submit(UseItemCommand{0});

    EXPECT_TRUE(logHas(fight.game, "Magic Missile is already in your spellbook."));
    EXPECT_EQ(inventoryCount(fight.game.snapshot(), "Scroll of Magic Missile"), 1);
}

TEST(Scrolls, ASpellAboveYourHighestSlotLevelCantBeCopiedUntilYouCanCastIt)
{
    StagedFight fight = wizardFacingGoblin();
    ASSERT_TRUE(fight.game.giveItem("scroll-of-shatter"));
    fight.game.submit(UseItemCommand{0});
    EXPECT_TRUE(logHas(fight.game, "Shatter is a 2nd-level spell: you can't copy it until you have 2nd-level slots."));
    EXPECT_EQ(inventoryCount(fight.game.snapshot(), "Scroll of Shatter"), 1);
    EXPECT_THAT(fight.game.playerCharacter().knownSpells, Not(Contains("shatter")));

    fight.game.gainExperience(900); // level 3: 2nd-level slots
    fight.game.submit(UseItemCommand{0});
    EXPECT_TRUE(logHas(fight.game, "You copy Shatter into your spellbook."));
    EXPECT_THAT(menuSpells(fight.game.snapshot()), Contains("shatter"));
}

TEST(Scrolls, AnotherClassesSpellCantBeCopied)
{
    StagedFight fight = wizardFacingGoblin();
    ASSERT_TRUE(fight.game.giveItem("scroll-of-guiding-bolt"));
    fight.game.submit(UseItemCommand{0});

    EXPECT_TRUE(logHas(fight.game, "Guiding Bolt is not a wizard spell: you can't copy it."));
    EXPECT_EQ(inventoryCount(fight.game.snapshot(), "Scroll of Guiding Bolt"), 1);
}

TEST(Scrolls, ANonWizardCantMakeSenseOfAScroll)
{
    for (const std::string classId : {"cleric", "fighter"}) {
        StagedFight fight = casterFight(goblinAcrossTheRoom, sittingTarget().json(), classId);
        ASSERT_TRUE(fight.game.giveItem("scroll-of-chromatic-orb"));
        fight.game.submit(UseItemCommand{0});

        EXPECT_TRUE(logHas(fight.game, "You can't make sense of the Scroll of Chromatic Orb.")) << classId;
        EXPECT_EQ(inventoryCount(fight.game.snapshot(), "Scroll of Chromatic Orb"), 1) << classId;
    }
}

TEST(Scrolls, CopyingIsNotPossibleInCombat)
{
    StagedFight fight = wizardFacingGoblin();
    ASSERT_TRUE(fight.game.giveItem("scroll-of-chromatic-orb"));
    startFightPlayerFirst(fight);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);

    fight.game.submit(UseItemCommand{0});
    EXPECT_TRUE(logHas(fight.game, "You can't copy a spell in the middle of a fight."));
    EXPECT_EQ(inventoryCount(fight.game.snapshot(), "Scroll of Chromatic Orb"), 1);
    EXPECT_TRUE(fight.game.snapshot().combat->actionAvailable); // nothing spent
}

TEST(Scrolls, AScrollIsUsableInTheInventory)
{
    StagedFight fight = wizardFacingGoblin();
    ASSERT_TRUE(fight.game.giveItem("scroll-of-chromatic-orb"));
    ASSERT_EQ(fight.game.snapshot().inventory.size(), 1u);
    EXPECT_TRUE(fight.game.snapshot().inventory[0].usable);
}

// --- Arcane Recovery -----------------------------------------------------------------------------

TEST(ArcaneRecovery, AWizardHasOneUsePerLongRest)
{
    StagedFight fight = wizardAtRest();
    EXPECT_EQ(maximumOf(fight.game.snapshot(), "arcane_recovery"), 1);
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "arcane_recovery"), 1);
}

TEST(ArcaneRecovery, AShortRestRecoversSlotsUpToHalfTheWizardsLevelRoundedUp)
{
    StagedFight fight = wizardAtRest();
    spendSlots(fight.game, 1, 2);

    fight.game.submit(ShortRestCommand{0});
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 1); // level 1: one level's worth
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "arcane_recovery"), 0);
    EXPECT_TRUE(logHas(fight.game, "Arcane Recovery: you regain 1 1st-level slot."));
}

TEST(ArcaneRecovery, ItRecoversTheHighestSlotsFirst)
{
    StagedFight fight = wizardAtRest();
    fight.game.gainExperience(900); // level 3: budget 2; slots 4 / 2
    spendSlots(fight.game, 1, 3);
    spendSlots(fight.game, 2, 1);

    fight.game.submit(ShortRestCommand{0});
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_2"), 2);
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 1);
    EXPECT_TRUE(logHas(fight.game, "Arcane Recovery: you regain 1 2nd-level slot."));
}

TEST(ArcaneRecovery, LowerSlotsFillTheRestOfTheBudget)
{
    StagedFight fight = wizardAtRest();
    fight.game.gainExperience(900); // level 3: budget 2
    spendSlots(fight.game, 1, 3);

    fight.game.submit(ShortRestCommand{0});
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 3);
    EXPECT_TRUE(logHas(fight.game, "Arcane Recovery: you regain 2 1st-level slots."));
}

TEST(ArcaneRecovery, IsKeptWhenNoSlotIsSpent)
{
    StagedFight fight = wizardAtRest();
    fight.game.submit(ShortRestCommand{0});

    EXPECT_EQ(usesLeft(fight.game.snapshot(), "arcane_recovery"), 1);
    EXPECT_FALSE(logHas(fight.game, "Arcane Recovery"));
}

TEST(ArcaneRecovery, ComesBackWithTheLongRestOnDescending)
{
    StagedFight fight = wizardAtRest();
    spendSlots(fight.game, 1, 1);
    fight.game.submit(ShortRestCommand{0});
    ASSERT_EQ(usesLeft(fight.game.snapshot(), "arcane_recovery"), 0);

    fight.game.submit(MoveCommand{Direction::East});
    fight.game.advanceTicks(200);
    fight.game.submit(StopMovingCommand{});
    fight.game.submit(DescendCommand{});
    ASSERT_EQ(fight.game.snapshot().stats.depth, 2);
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "arcane_recovery"), 1);
}

// A level-11 wizard on a slot table where every level has one 1st-level and one 6th-level slot:
// its Arcane Recovery budget (6) would cover the 6th-level slot if that were allowed.
StagedFight levelElevenWizardWithSixthLevelSlots()
{
    std::string rows;
    for (int level = 1; level <= 11; ++level) {
        rows += (level > 1 ? ", " : "") + std::string{R"({ "level": )"} + std::to_string(level)
            + R"(, "slots": [1, 0, 0, 0, 0, 1] })";
    }
    StagedOptions options = spellOptions();
    options.extraFiles["spells.json"] = R"({ "slotTables": { "full": [ )" + rows + R"( ] }, "spells": [
        { "id": "fire_bolt", "name": "Fire Bolt", "level": 0, "classes": ["wizard"], "range": 120,
          "resolution": "attack", "effect": "damage", "dice": "1d10" },
        { "id": "magic_missile", "name": "Magic Missile", "level": 1, "classes": ["wizard"], "range": 120,
          "resolution": "automatic", "effect": "damage", "dice": "1d4+1", "darts": 3 } ] })";
    options.extraFiles["items.json"] = R"({ "items": [] })";
    StagedFight fight = wizardAtRest(options);
    PlayerCharacter wizard = fight.game.playerCharacter();
    wizard.level = 11;
    fight.game.setPlayerCharacter(wizard);
    return fight;
}

TEST(ArcaneRecovery, NeverRecoversSlotsOfSixthLevelOrHigher)
{
    StagedFight fight = levelElevenWizardWithSixthLevelSlots();
    spendSlots(fight.game, 1, 1);
    spendSlots(fight.game, 6, 1);

    fight.game.submit(ShortRestCommand{0});
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_6"), 0);
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 1);
    EXPECT_TRUE(logHas(fight.game, "Arcane Recovery: you regain 1 1st-level slot."));
}

TEST(ArcaneRecovery, IsNotUsedWhenOnlySixthLevelOrHigherSlotsAreSpent)
{
    StagedFight fight = levelElevenWizardWithSixthLevelSlots();
    spendSlots(fight.game, 6, 1);

    fight.game.submit(ShortRestCommand{0});
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "arcane_recovery"), 1);
}

} // namespace
} // namespace dungeon::test
