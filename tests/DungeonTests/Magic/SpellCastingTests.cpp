// Spells (spec stories 68-75): 5e slots from a table in the data, unlimited cantrips, attack-roll
// and saving-throw spells with the rolls in the log, 3x3 area spells that catch the caster too,
// the Cleric's whole class list, and casting from exploration starting combat.
//
// The casters come from the `spells` fixture (Support/SpellTestSupport.h): a level-1 cleric has
// 10 HP, spell save DC 13 and +5 to hit with spells; its slot table is 2 / 3 / 4+2.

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

StagedFight clericFacingGoblin()
{
    return casterFight(goblinAcrossTheRoom, sittingTarget().json());
}

// The goblin's id (the only monster placed).
constexpr int goblinId = 1;

// --- Slots and the spell list --------------------------------------------------------------------

TEST(SpellSlots, AClericStartsWithTheFirstRowOfItsSlotTable)
{
    StagedFight fight = clericFacingGoblin();
    const Snapshot snapshot = fight.game.snapshot();

    EXPECT_EQ(maximumOf(snapshot, "spell_slot_1"), 2);
    EXPECT_EQ(usesLeft(snapshot, "spell_slot_1"), 2);
    EXPECT_EQ(maximumOf(snapshot, "spell_slot_2"), -1);
    ASSERT_TRUE(snapshot.spellcasting.has_value());
    EXPECT_EQ(snapshot.spellcasting->ability, "WIS");
    EXPECT_EQ(snapshot.spellcasting->saveDc, 13);    // 8 + 2 + WIS 3
    EXPECT_EQ(snapshot.spellcasting->attackBonus, 5); // 2 + WIS 3
}

TEST(SpellSlots, LevellingUpGrantsTheTablesSlotsAndTheLevelUpMessageSaysSo)
{
    StagedFight fight = clericFacingGoblin();
    fight.game.gainExperience(900); // level 3

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(maximumOf(snapshot, "spell_slot_1"), 4);
    EXPECT_EQ(maximumOf(snapshot, "spell_slot_2"), 2);
    EXPECT_EQ(usesLeft(snapshot, "spell_slot_2"), 2); // new slots arrive ready
    EXPECT_TRUE(logHas(fight.game, "You reach level 2!"));
    EXPECT_TRUE(logHas(fight.game, "+1 1st-level slot."));
    EXPECT_TRUE(logHas(fight.game, "+1 1st-level slot, +2 2nd-level slots."));
}

TEST(SpellSlots, PastTheTableCastersKeepGainingSlotsOnTheConfiguredRule)
{
    StagedFight fight = clericFacingGoblin(); // the fixture table ends at level 3; one extra slot every 2 levels
    fight.game.gainExperience(2700);          // level 4: one level past, nothing yet
    EXPECT_EQ(maximumOf(fight.game.snapshot(), "spell_slot_1"), 4);

    fight.game.gainExperience(6500 - 2700); // level 5: an extra 1st-level slot
    EXPECT_EQ(maximumOf(fight.game.snapshot(), "spell_slot_1"), 5);
    EXPECT_EQ(maximumOf(fight.game.snapshot(), "spell_slot_2"), 2);
    EXPECT_EQ(maximumOf(fight.game.snapshot(), "spell_slot_3"), -1); // never new spell levels
}

TEST(SpellList, AClericKnowsItsWholeClassListUpToItsHighestSlotLevel)
{
    StagedFight fight = clericFacingGoblin();
    EXPECT_THAT(menuSpells(fight.game.snapshot()),
        ElementsAre("sacred_flame", "cure_wounds", "guiding_bolt", "holy_burst")); // no wizard spells, no 2nd level

    fight.game.gainExperience(900); // level 3: 2nd-level slots
    EXPECT_THAT(menuSpells(fight.game.snapshot()), Contains("spiritual_weapon"));
}

TEST(SpellList, AWizardCastsOnlyTheSpellsItKnows)
{
    StagedFight fight = casterFight(goblinAcrossTheRoom, sittingTarget().json(), "wizard");
    EXPECT_THAT(menuSpells(fight.game.snapshot()), ElementsAre("fire_bolt", "magic_missile")); // its starting spellbook
    EXPECT_EQ(fight.game.snapshot().spellcasting->ability, "INT");

    PlayerCharacter wizard = fight.game.playerCharacter();
    wizard.knownSpells = {"magic_missile", "fire_bolt", "sacred_flame"}; // a cleric spell is fine if known
    fight.game.setPlayerCharacter(wizard);
    EXPECT_THAT(menuSpells(fight.game.snapshot()), ElementsAre("sacred_flame", "fire_bolt", "magic_missile"));
}

TEST(SpellList, ANonCasterHasNoCastingMenu)
{
    StagedFight fight = casterFight(goblinAcrossTheRoom, sittingTarget().json(), "fighter");
    EXPECT_FALSE(fight.game.snapshot().spellcasting.has_value());

    fight.game.submit(CastSpellCommand{"sacred_flame"});
    EXPECT_TRUE(logHas(fight.game, "You can't cast Sacred Flame."));
}

// --- Spending slots ------------------------------------------------------------------------------

TEST(SpellSlots, CastingALevelledSpellSpendsASlotUntilNoneAreLeft)
{
    StagedFight fight = clericFacingGoblin();
    PlayerCharacter cleric = fight.game.playerCharacter();
    cleric.hitPoints = 1;
    fight.game.setPlayerCharacter(cleric);

    fight.dice.forceDie(8, 4);
    fight.game.submit(CastSpellCommand{"cure_wounds"}); // exploring: free, on yourself
    EXPECT_EQ(fight.game.snapshot().stats.hp, 8);       // 1 + 4 + WIS 3
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 1);
    EXPECT_TRUE(logHas(fight.game, "You cast Cure Wounds with a 1st-level slot."));
    EXPECT_TRUE(logHas(fight.game, "You regain 7 HP (1d8+3: 4 + 3)."));

    fight.dice.forceDie(8, 8);
    fight.game.submit(CastSpellCommand{"cure_wounds"});
    EXPECT_EQ(fight.game.snapshot().stats.hp, 10); // never past the maximum
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 0);

    fight.game.submit(CastSpellCommand{"cure_wounds"});
    EXPECT_TRUE(logHas(fight.game, "You have no spell slots left for Cure Wounds."));
    EXPECT_EQ(fight.dice.pending(), 0u);
    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Exploration);
}

TEST(SpellSlots, CantripsAreUnlimited)
{
    StagedFight fight = clericFacingGoblin();
    startFightPlayerFirst(fight);
    for (int round = 0; round < 3; ++round) {
        fight.dice.forceD20(1); // the goblin's save fails
        fight.dice.forceDie(8, 1);
        fight.game.submit(CastSpellCommand{"sacred_flame"});
        fight.game.submit(EndTurnCommand{});
    }

    EXPECT_EQ(logCount(fight.game, "You cast Sacred Flame at the goblin."), 3);
    EXPECT_EQ(monsterHitPoints(fight.game.snapshot(), goblinId), 27);
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 2);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(SpellCasting, CostsTheActionInCombat)
{
    StagedFight fight = clericFacingGoblin();
    startFightPlayerFirst(fight);
    fight.dice.forceD20(1);
    fight.dice.forceDie(8, 1);
    fight.game.submit(CastSpellCommand{"sacred_flame"});
    fight.game.submit(CastSpellCommand{"guiding_bolt"});

    EXPECT_TRUE(logHas(fight.game, "You have already used your action this turn."));
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 2); // nothing spent
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(SpellCasting, ABonusActionSpellFollowsAnActionSpell)
{
    StagedFight fight = clericFacingGoblin();
    fight.game.gainExperience(900); // level 3: Spiritual Weapon
    startFightPlayerFirst(fight);
    fight.dice.forceD20(1);
    fight.dice.forceDie(8, 1);
    fight.game.submit(CastSpellCommand{"sacred_flame"});
    fight.dice.forceD20(10);
    fight.dice.forceDie(8, 5);
    fight.game.submit(CastSpellCommand{"spiritual_weapon"});

    EXPECT_TRUE(logHas(fight.game, "Spiritual Weapon at the goblin: 10 + 5 = 15 vs AC 12, hit for 8"));
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_2"), 1);
    EXPECT_EQ(monsterHitPoints(fight.game.snapshot(), goblinId), 30 - 1 - 8);
}

// --- Attack rolls and saving throws --------------------------------------------------------------

TEST(SpellAttacks, AnAttackRollSpellHitsOnSpellAttackBonusVersusAc)
{
    StagedFight fight = clericFacingGoblin();
    startFightPlayerFirst(fight);
    fight.dice.forceD20(7);
    for (const int die : {1, 2, 3, 4}) {
        fight.dice.forceDie(6, die);
    }
    fight.game.submit(CastSpellCommand{"guiding_bolt"});

    EXPECT_TRUE(logHas(fight.game, "Guiding Bolt at the goblin: 7 + 5 = 12 vs AC 12, hit for 10 (4d6: 1 + 2 + 3 + 4)."));
    EXPECT_EQ(monsterHitPoints(fight.game.snapshot(), goblinId), 20);
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 1);
}

TEST(SpellAttacks, AMissStillSpendsTheSlot)
{
    StagedFight fight = clericFacingGoblin();
    startFightPlayerFirst(fight);
    fight.dice.forceD20(6); // 11 vs AC 12
    fight.game.submit(CastSpellCommand{"guiding_bolt"});

    EXPECT_TRUE(logHas(fight.game, "Guiding Bolt at the goblin: 6 + 5 = 11 vs AC 12, miss."));
    EXPECT_EQ(monsterHitPoints(fight.game.snapshot(), goblinId), 30);
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 1);
}

TEST(SpellAttacks, MagicMissileDartsAlwaysHit)
{
    StagedFight fight = casterFight(goblinAcrossTheRoom, sittingTarget().json(), "wizard");
    PlayerCharacter wizard = fight.game.playerCharacter();
    wizard.knownSpells = {"magic_missile"};
    fight.game.setPlayerCharacter(wizard);
    startFightPlayerFirst(fight);
    for (const int die : {1, 2, 4}) {
        fight.dice.forceDie(4, die);
    }
    fight.game.submit(CastSpellCommand{"magic_missile"});

    EXPECT_EQ(monsterHitPoints(fight.game.snapshot(), goblinId), 30 - (2 + 3 + 5));
    EXPECT_EQ(logCount(fight.game, "Magic Missile: a dart hits the goblin"), 3);
}

TEST(SpellSaves, AFailedSaveTakesTheFullDamage)
{
    StagedFight fight = clericFacingGoblin();
    startFightPlayerFirst(fight);
    fight.dice.forceD20(12);
    fight.dice.forceDie(8, 6);
    fight.game.submit(CastSpellCommand{"sacred_flame"});

    EXPECT_TRUE(logHas(fight.game, "The goblin makes a DEX save: 12 + 0 = 12 vs DC 13, failure."));
    EXPECT_TRUE(logHas(fight.game, "The goblin takes 6 radiant damage."));
    EXPECT_EQ(monsterHitPoints(fight.game.snapshot(), goblinId), 24);
}

TEST(SpellSaves, ASuccessfulSaveAgainstANoDamageOnSaveSpellTakesNothing)
{
    StagedFight fight = clericFacingGoblin();
    startFightPlayerFirst(fight);
    fight.dice.forceD20(13);
    fight.dice.forceDie(8, 6);
    fight.game.submit(CastSpellCommand{"sacred_flame"});

    EXPECT_TRUE(logHas(fight.game, "The goblin makes a DEX save: 13 + 0 = 13 vs DC 13, success."));
    EXPECT_EQ(monsterHitPoints(fight.game.snapshot(), goblinId), 30);
}

TEST(SpellSaves, ASuccessfulSaveAgainstAHalfOnSaveSpellHalvesTheDamage)
{
    StagedFight fight = clericFacingGoblin();
    startFightPlayerFirst(fight);
    fight.game.submit(CastSpellCommand{"holy_burst"}); // an area: targeting opens even for one target
    fight.dice.forceDie(6, 5);
    fight.dice.forceDie(6, 4);
    fight.dice.forceD20(20);
    fight.game.submit(ConfirmTargetCommand{});

    EXPECT_TRUE(logHas(fight.game, "Holy Burst: 9 radiant damage (2d6: 5 + 4)."));
    EXPECT_TRUE(logHas(fight.game, "The goblin takes 4 radiant damage."));
    EXPECT_EQ(monsterHitPoints(fight.game.snapshot(), goblinId), 26);
}

TEST(SpellSaves, CantripDamageScalesWithTheCastersLevel)
{
    StagedFight fight = clericFacingGoblin();
    fight.game.gainExperience(6500); // level 5: Sacred Flame rolls 2d8
    startFightPlayerFirst(fight);
    fight.dice.forceD20(1);
    fight.dice.forceDie(8, 3);
    fight.dice.forceDie(8, 4);
    fight.game.submit(CastSpellCommand{"sacred_flame"});

    EXPECT_EQ(monsterHitPoints(fight.game.snapshot(), goblinId), 23);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

// --- Exploration ---------------------------------------------------------------------------------

TEST(SpellCasting, CastingAtAnUnawareMonsterStartsCombatWithAdvantage)
{
    StagedMonster goblin = sittingTarget();
    goblin.detectionRadius = 0; // it hasn't noticed you
    StagedFight fight = casterFight(goblinAcrossTheRoom, goblin.json());
    fight.dice.forceD20(20); // your initiative
    fight.dice.forceD20(1);  // the goblin's
    fight.dice.forceD20(3);  // the attack, with advantage: two d20s, the higher counts
    fight.dice.forceD20(15);
    for (int i = 0; i < 4; ++i) {
        fight.dice.forceDie(6, 1);
    }
    fight.game.submit(CastSpellCommand{"guiding_bolt"}); // one candidate: cast at once

    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Combat);
    EXPECT_TRUE(logHas(fight.game, "Combat!"));
    EXPECT_TRUE(logHas(fight.game, "Guiding Bolt at the goblin: 15 + 5 = 20 vs AC 12, advantage (3 dropped), hit for 4"));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

// --- Areas and friendly fire ---------------------------------------------------------------------

// You at (2,2) with a goblin right next to you at (3,2).
const std::vector<std::string> goblinAtYourSide{
    "#########",
    "#.......#",
    "#.@g....#",
    "#>......#",
    "#########",
};

TEST(AreaSpells, ThePreviewShowsTheAreaAndThatItWillCatchYou)
{
    StagedFight fight = casterFight(goblinAtYourSide, sittingTarget().json());
    startFightPlayerFirst(fight);
    fight.game.submit(CastSpellCommand{"holy_burst"});

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_TRUE(snapshot.targeting.has_value());
    EXPECT_EQ(snapshot.targeting->action, "Holy Burst");
    EXPECT_EQ(snapshot.targeting->areaRadius, 1);
    EXPECT_EQ(snapshot.targeting->target, goblinId);
    EXPECT_THAT(snapshot.targeting->area, Contains(snapshot.playerPosition));
    EXPECT_THAT(snapshot.targeting->affected, ElementsAre(playerCombatant, goblinId));
    EXPECT_EQ(usesLeft(snapshot, "spell_slot_1"), 2); // nothing is spent while aiming
}

TEST(AreaSpells, TheCasterNextToTheTargetIsCaughtAndSavesToo)
{
    StagedFight fight = casterFight(goblinAtYourSide, sittingTarget().json());
    startFightPlayerFirst(fight);
    fight.game.submit(CastSpellCommand{"holy_burst"});
    fight.dice.forceDie(6, 5);
    fight.dice.forceDie(6, 4);
    fight.dice.forceD20(2); // your save (you come first, row by row)
    fight.dice.forceD20(2); // the goblin's
    fight.game.submit(ConfirmTargetCommand{});

    EXPECT_TRUE(logHas(fight.game, "You make a DEX save: 2 + 0 = 2 vs DC 13, failure."));
    EXPECT_TRUE(logHas(fight.game, "You take 9 radiant damage."));
    EXPECT_EQ(fight.game.snapshot().stats.hp, 1);
    EXPECT_EQ(monsterHitPoints(fight.game.snapshot(), goblinId), 21);
    EXPECT_EQ(usesLeft(fight.game.snapshot(), "spell_slot_1"), 1);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(AreaSpells, YourOwnSpellCanKillYou)
{
    StagedFight fight = casterFight(goblinAtYourSide, sittingTarget().json());
    startFightPlayerFirst(fight);
    fight.game.submit(CastSpellCommand{"holy_burst"});
    fight.dice.forceDie(6, 6);
    fight.dice.forceDie(6, 6);
    fight.dice.forceD20(1);
    fight.dice.forceD20(1);
    fight.game.submit(ConfirmTargetCommand{});

    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Dead);
    EXPECT_TRUE(logHas(fight.game, "Killed by your own Holy Burst"));
}

TEST(AreaSpells, ACasterOutsideTheAreaIsNotCaught)
{
    StagedFight fight = clericFacingGoblin(); // the goblin is 3 squares away
    startFightPlayerFirst(fight);
    fight.game.submit(CastSpellCommand{"holy_burst"});

    const Snapshot snapshot = fight.game.snapshot();
    ASSERT_TRUE(snapshot.targeting.has_value());
    EXPECT_THAT(snapshot.targeting->affected, Not(Contains(playerCombatant)));
}

} // namespace
} // namespace dungeon::test
