// Targeting (spec stories 64-67): creature-based, never tile-based. The attack-with-targeting
// command lists the valid targets (monsters on revealed squares, within the action's range and,
// past arm's length, in line of sight) nearest first, lowest id on a tie. Next/Previous cycle,
// Confirm resolves the action on the current target, Cancel backs out, and the last target is
// preselected next time while it is still valid.

#include "Support/CombatTestSupport.h"
#include "Support/ItemTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::HasSubstr;
using ::testing::IsEmpty;

// A shortbow (80 ft: 16 squares), a sling (20 ft: 4 squares) and their ammunition.
std::string rangedItems()
{
    return itemsFile(R"j(
        { "id": "shortbow", "name": "Shortbow", "glyph": "}", "kind": "weapon",
          "weapon": { "damage": "1d6", "properties": ["twoHanded"], "ranged": { "range": 80, "ammo": "arrow" } } },
        { "id": "sling", "name": "Sling", "glyph": "}", "kind": "weapon",
          "weapon": { "damage": "1d4", "ranged": { "range": 20, "ammo": "bullet" } } },
        { "id": "arrow", "name": "Arrow", "glyph": "/", "kind": "misc", "stackable": true },
        { "id": "bullet", "name": "Sling Bullet", "glyph": "*", "kind": "misc", "stackable": true },
        )j" + healingPotionJson());
}

// Goblins that never notice you (detection 0) and never move (speed 1 ft), with 30 HP: you can
// pick them off one by one without the fight changing the distances.
std::string sittingGoblins()
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.detectionRadius = 0;
    goblin.speed = 1; // under one square a turn
    goblin.hitPoints = 30;
    return goblin.json();
}

// Four goblins in an open room. In placement order (= id order, row by row) they are
//   id 1 at (6,1), 5 squares away;  id 2 at (3,2), 2 away;
//   id 3 at (2,3), 2 away;          id 4 at (5,3), 4 away.
// Nearest first, lowest id on a tie: 2, 3, 4, 1.
const std::vector<std::string> fourGoblins{
    "##########",
    "#@....g..#",
    "#..g.....#",
    "#>g..g...#",
    "##########",
};

// You (the test hero) holding `weapon` (from rangedItems) with 10 of its ammunition.
StagedFight archerAmong(const std::vector<std::string>& rows, const std::string& weapon = "shortbow",
    StagedLayout layout = StagedLayout::OneRoom)
{
    StagedOptions options = withItems(rangedItems());
    options.layout = layout;
    StagedFight fight = makeStagedFight(rows, sittingGoblins(), options);
    fight.game.setPlayerCharacter(testHero());
    EXPECT_TRUE(fight.game.giveItem(weapon));
    fight.game.submit(EquipCommand{0});
    EXPECT_TRUE(fight.game.giveItem(weapon == "sling" ? "bullet" : "arrow", 10));
    return fight;
}

// The targeting view; an empty one (failing the test) when targeting is not on.
TargetingView targeting(const Snapshot& snapshot)
{
    EXPECT_TRUE(snapshot.targeting.has_value()) << "not targeting";
    return snapshot.targeting.value_or(TargetingView{});
}

// The inventory slot holding `name`.
int slotOf(const Game& game, const std::string& name)
{
    const Snapshot snapshot = game.snapshot();
    const InventorySlotView* slot = slotNamed(snapshot, name);
    EXPECT_NE(slot, nullptr) << name << " is not in the pack";
    return slot == nullptr ? 0 : static_cast<int>(slot - snapshot.inventory.data());
}

std::vector<int> hitPointsOf(const Game& game)
{
    std::vector<int> hitPoints;
    for (const MonsterView& monster : game.snapshot().monsters) {
        hitPoints.push_back(monster.hitPoints);
    }
    return hitPoints;
}

// --- Cycling order ------------------------------------------------------------------------------

TEST(Targeting, TargetsAreListedNearestFirstWithTheLowerIdWinningATie)
{
    StagedFight fight = archerAmong(fourGoblins);

    fight.game.submit(TargetAttackCommand{});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_THAT(targeting(snapshot).candidates, ElementsAre(2, 3, 4, 1));
    EXPECT_EQ(targeting(snapshot).target, 2);
}

TEST(Targeting, NextAndPreviousCycleThroughTheTargetsAndWrapAround)
{
    StagedFight fight = archerAmong(fourGoblins);
    fight.game.submit(TargetAttackCommand{});

    std::vector<int> forward;
    for (int i = 0; i < 4; ++i) {
        fight.game.submit(NextTargetCommand{});
        forward.push_back(targeting(fight.game.snapshot()).target);
    }
    std::vector<int> backward;
    for (int i = 0; i < 2; ++i) {
        fight.game.submit(PreviousTargetCommand{});
        backward.push_back(targeting(fight.game.snapshot()).target);
    }

    EXPECT_THAT(forward, ElementsAre(3, 4, 1, 2));
    EXPECT_THAT(backward, ElementsAre(1, 4));
}

TEST(Targeting, TheLogNamesEachSelectedTargetWithItsHitPoints)
{
    StagedFight fight = archerAmong(fourGoblins);

    fight.game.submit(TargetAttackCommand{});
    fight.game.submit(NextTargetCommand{});

    const std::vector<std::string>& log = fight.game.messages();
    ASSERT_GE(log.size(), 3u);
    EXPECT_THAT(std::vector<std::string>(log.end() - 3, log.end()),
        ElementsAre("Aiming your Shortbow.", "Target: goblin (30 HP).", "Target: goblin (30 HP)."));
}

// --- Range filtering ----------------------------------------------------------------------------

TEST(Targeting, OnlyTargetsWithinTheWeaponsRangeAreValid)
{
    StagedFight fight = archerAmong(fourGoblins, "sling"); // 20 ft: 4 squares

    fight.game.submit(TargetAttackCommand{});

    EXPECT_THAT(targeting(fight.game.snapshot()).candidates, ElementsAre(2, 3, 4));
}

TEST(Targeting, TargetsOnHiddenSquaresAreNotValid)
{
    // A corridor reveals 3 squares around you: the goblins at 4 and 5 squares stay hidden.
    StagedFight fight = archerAmong(fourGoblins, "shortbow", StagedLayout::Corridor);

    fight.game.submit(TargetAttackCommand{});

    EXPECT_THAT(targeting(fight.game.snapshot()).candidates, ElementsAre(2, 3));
}

TEST(Targeting, TargetsOutOfLineOfSightAreNotValid)
{
    StagedFight fight = archerAmong({
        "########",
        "#@.#g..#", // id 1: behind the pillar
        "#..g...#", // id 2, 2 squares away
        "#>...g.#", // id 3, 4 squares away
        "########",
    });

    fight.game.submit(TargetAttackCommand{});

    EXPECT_THAT(targeting(fight.game.snapshot()).candidates, ElementsAre(2, 3));
}

// --- Confirm and the single-target shortcut -----------------------------------------------------

TEST(Targeting, ConfirmingShootsTheCurrentTargetAndUsesUpAnArrow)
{
    StagedFight fight = archerAmong(fourGoblins);
    fight.game.submit(TargetAttackCommand{});
    fight.game.submit(NextTargetCommand{}); // goblin 3
    fight.dice.forceD20(20); // you win initiative
    fight.dice.forceD20(1);
    fight.dice.forceD20(15); // your shot: 15 + 2 (DEX +0, proficiency +2) = 17 vs AC 12
    fight.dice.forceDie(6, 4);

    fight.game.submit(ConfirmTargetCommand{});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_FALSE(snapshot.targeting.has_value());
    EXPECT_EQ(snapshot.mode, GameMode::Combat);
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("You shoot the goblin with your Shortbow: 15 + 2 = 17")));
    EXPECT_THAT(hitPointsOf(fight.game), ElementsAre(30, 30, 26, 30));
    EXPECT_EQ(slotNamed(snapshot, "Arrow")->quantity, 9);
}

TEST(Targeting, WithOnlyOneValidTargetTheAttackGoesStraightAtIt)
{
    StagedFight fight = archerAmong({
        "#######",
        "#@..g.#",
        "#>....#",
        "#######",
    });

    fight.game.submit(TargetAttackCommand{});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_FALSE(snapshot.targeting.has_value());
    EXPECT_EQ(snapshot.mode, GameMode::Combat);
    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("You shoot the goblin with your Shortbow")));
    EXPECT_EQ(slotNamed(snapshot, "Arrow")->quantity, 9);
}

TEST(Targeting, WithNoValidTargetNothingHappens)
{
    StagedFight fight = archerAmong(fourGoblins, "sling");
    fight.game.submit(UnequipCommand{EquipmentSlot::MainHand}); // bare hands: only adjacent goblins

    fight.game.submit(TargetAttackCommand{});

    EXPECT_FALSE(fight.game.snapshot().targeting.has_value());
    EXPECT_EQ(fight.game.messages().back(), "There is nothing in reach to attack.");
}

TEST(Targeting, WithoutAmmunitionTargetingDoesNotStart)
{
    StagedFight fight = archerAmong(fourGoblins);
    fight.game.submit(DropItemCommand{slotOf(fight.game, "Arrow")});

    fight.game.submit(TargetAttackCommand{});

    EXPECT_FALSE(fight.game.snapshot().targeting.has_value());
    EXPECT_EQ(fight.game.messages().back(), "You have no Arrow left for your Shortbow.");
}

TEST(Targeting, AWeaponAttackHasNoAreaOfEffect)
{
    StagedFight fight = archerAmong(fourGoblins);

    fight.game.submit(TargetAttackCommand{});

    EXPECT_THAT(targeting(fight.game.snapshot()).area, IsEmpty());
    EXPECT_THAT(targeting(fight.game.snapshot()).affected, IsEmpty());
}

// --- Cancel -------------------------------------------------------------------------------------

TEST(Targeting, CancellingBacksOutWithoutAttacking)
{
    StagedFight fight = archerAmong(fourGoblins);
    fight.game.submit(TargetAttackCommand{});
    fight.game.submit(NextTargetCommand{});

    fight.game.submit(CancelTargetingCommand{});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_FALSE(snapshot.targeting.has_value());
    EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    EXPECT_EQ(fight.game.messages().back(), "Targeting cancelled.");
    EXPECT_THAT(hitPointsOf(fight.game), ElementsAre(30, 30, 30, 30));
    EXPECT_EQ(slotNamed(snapshot, "Arrow")->quantity, 10);
}

TEST(Targeting, ACancelledChoiceIsNotRemembered)
{
    StagedFight fight = archerAmong(fourGoblins);
    fight.game.submit(TargetAttackCommand{});
    fight.game.submit(NextTargetCommand{});
    fight.game.submit(CancelTargetingCommand{});

    fight.game.submit(TargetAttackCommand{});

    EXPECT_EQ(targeting(fight.game.snapshot()).target, 2);
}

TEST(Targeting, WhileAimingTimeStandsStillAndOtherCommandsWait)
{
    StagedFight fight = archerAmong(fourGoblins);
    fight.game.submit(TargetAttackCommand{});
    const Position start = fight.game.snapshot().playerPosition;
    const std::uint64_t tick = fight.game.snapshot().tick;

    fight.game.submit(MoveCommand{Direction::East});
    fight.game.advanceTicks(10);

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(snapshot.playerPosition, start);
    EXPECT_EQ(snapshot.tick, tick);
    EXPECT_TRUE(snapshot.targeting.has_value());
}

// --- Remembering --------------------------------------------------------------------------------

TEST(Targeting, TheLastTargetIsPreselectedNextTime)
{
    StagedFight fight = archerAmong(fourGoblins);
    fight.game.submit(TargetAttackCommand{});
    fight.game.submit(NextTargetCommand{});
    fight.game.submit(NextTargetCommand{}); // goblin 4
    fight.dice.forceD20(20); // you win initiative
    fight.dice.forceD20(1);
    fight.game.submit(ConfirmTargetCommand{});
    fight.game.submit(EndTurnCommand{}); // goblin 4 can't reach you; back to you

    fight.game.submit(TargetAttackCommand{});

    const TargetingView view = targeting(fight.game.snapshot());
    EXPECT_THAT(view.candidates, ElementsAre(2, 3, 4, 1));
    EXPECT_EQ(view.target, 4);
    EXPECT_EQ(fight.game.messages().back(), "Target: goblin (" + std::to_string(hitPointsOf(fight.game)[3]) + " HP).");
}

TEST(Targeting, AnyAttackOnAMonsterMakesItTheLastTarget)
{
    StagedFight fight = archerAmong(fourGoblins);
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.game.submit(AttackCommand{1}); // the farthest goblin, by id
    fight.game.submit(EndTurnCommand{});

    fight.game.submit(TargetAttackCommand{});

    EXPECT_EQ(targeting(fight.game.snapshot()).target, 1);
}

TEST(Targeting, ALastTargetThatIsNoLongerValidFallsBackToTheNearest)
{
    StagedFight fight = archerAmong(fourGoblins);
    ASSERT_TRUE(fight.game.giveItem("sling"));
    ASSERT_TRUE(fight.game.giveItem("bullet", 10));
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.game.submit(AttackCommand{1}); // 5 squares: in the shortbow's range
    fight.game.submit(EndTurnCommand{});
    fight.game.submit(EquipCommand{slotOf(fight.game, "Sling")}); // 4 squares: goblin 1 is now out of range

    fight.game.submit(TargetAttackCommand{});

    const TargetingView view = targeting(fight.game.snapshot());
    EXPECT_THAT(view.candidates, ElementsAre(2, 3, 4));
    EXPECT_EQ(view.target, 2);
}

} // namespace
} // namespace dungeon::test