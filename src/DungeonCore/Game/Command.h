#pragma once

#include "Combat/PlayerGear.h"
#include "Core/Abilities.h"
#include "Items/Equipment.h"
#include "World/Direction.h"

#include <optional>
#include <string>
#include <variant>

namespace dungeon {

// Discrete player commands accepted by Game::submit. One struct per command; each gets a
// matching Game::handle overload. Add new commands by appending a struct and a variant entry.

// Exploration: step one square now in one of eight directions, then keep stepping once per
// movement interval (as real time advances) until a StopMovingCommand or another move arrives.
// Combat: one step, paid from the turn's movement (no repeat); moving into a monster attacks it.
struct MoveCommand {
    Direction direction;
};

// The movement key was released: stop repeating the held move.
struct StopMovingCommand {};

// Toggle pause. While paused, ticks don't advance the real-time simulation and moves are ignored.
struct PauseCommand {};

// Take the down-stair the player is standing on: the current floor is discarded and a new one
// is generated one level deeper. Refused anywhere but on the down-stair.
struct DescendCommand {};

// Combat, on your turn: attack with your weapon, spending your action. Exploring: the same
// attack starts combat (a monster that hadn't noticed you is surprised). `target` is a monster id
// (MonsterView::id); without one, the nearest monster in reach (lowest id on a tie).
struct AttackCommand {
    std::optional<int> target;
};

// Combat, on your turn: end it, giving up whatever movement and actions are left.
struct EndTurnCommand {};

// Character creation: pick a class / race by id (CreationOption::id). Picking again changes it.
struct ChooseClassCommand {
    std::string classId;
};
struct ChooseRaceCommand {
    std::string raceId;
};
// Character creation: accept the rolls and choices and start exploring. Refused (with a log
// line) until both a class and a race are chosen.
struct ConfirmCharacterCommand {};

// Pick up everything on the player's square (walking onto items picks them up as well).
// Free, in combat too. Gold goes to the purse; items that need a slot when all 20 are taken
// stay on the floor.
struct PickUpCommand {};

// Use the item in inventory slot `slot` (an index into Snapshot::inventory), e.g. drink a potion.
// In combat, on your turn only, and it costs your action. A spell scroll: a Wizard copies the
// spell into its spellbook (exploring only; Game/GameWizard.cpp); anyone else can't read it.
struct UseItemCommand {
    int slot = 0;
};

// Drop the whole stack in inventory slot `slot` onto the player's square. Free.
struct DropItemCommand {
    int slot = 0;
};

// Wear or wield the item in inventory slot `slot`, in equipment slot `to` (by default the
// item's usual slot: weapons in the main hand, shields in the off hand, rings in the first free
// ring slot; name OffHand to hold a light weapon there). Whatever was in that slot goes back to
// the pack. Refused, with a log line, when the item doesn't fit (Items/Equipment.h:
// equipProblem). Free; in combat on your turn only, and armour can't be changed in a fight.
struct EquipCommand {
    int slot = 0;
    std::optional<EquipmentSlot> to;
};

// Take off what is in equipment slot `slot` and put it in the pack (refused when the pack is
// full). Free; in combat on your turn only, and not armour.
struct UnequipCommand {
    EquipmentSlot slot = EquipmentSlot::MainHand;
};

// Drop what is in equipment slot `slot` onto the player's square (it needs no room in the pack).
// Free; in combat on your turn only, and not armour.
struct DropEquippedCommand {
    EquipmentSlot slot = EquipmentSlot::MainHand;
};

// Combat, on your turn, after attacking with your action: attack with the light weapon in your
// off hand, spending your bonus action (5e two-weapon fighting: no ability modifier to damage).
// `target` as for AttackCommand.
struct OffHandAttackCommand {
    std::optional<int> target;
};

// Spend the oldest pending ability score improvement (PlayerStats::pendingAbilityPoints).
// A 2-point (5e) improvement: +2 to `first`, or +1 to `first` and +1 to `second`. A 1-point
// improvement (past level 20): +1 to `first`, with no `second`. Refused (with a log line) if none
// is pending or a score would pass the maximum (20). Free, at any time: it never blocks play.
struct ImproveAbilitiesCommand {
    Ability first = Ability::Strength;
    std::optional<Ability> second;
};

// The Rogue's Cunning Action (from level 2): one of these as a bonus action, in combat on your turn.
// 5e's third option, Disengage, is left out: there are no opportunity attacks to escape.
enum class CunningAction {
    Dash, // a second helping of movement (your speed again) this turn
    // Slip out of the enemies' notice: automatic where no enemy in the fight can see you, else a
    // Stealth check against the best passive Perception among those that can. While hidden, your
    // next attack has advantage (and so can Sneak Attack); attacking ends it, and so does the end
    // of your next turn.
    Hide,
};
struct CunningActionCommand {
    CunningAction action = CunningAction::Dash;
};

// Merchant mode: buy one of offer `offer` (an index into Snapshot::shop->offers) for its price.
struct BuyCommand {
    int offer = 0;
};

// Merchant mode: sell one of the item in inventory slot `slot` for its sell price
// (Snapshot::shop->sellPrices[slot]).
struct SellCommand {
    int slot = 0;
};

// Merchant mode: stop trading and go back to exploring.
struct LeaveMerchantCommand {};

// Targeting (Combat/Targeting.h): attack with the weapon in `hand`, choosing the target. With no
// valid target it is refused with a log line; with exactly one it attacks that one at once (as
// AttackCommand); with more it starts targeting (Snapshot::targeting), the last target preselected
// if it is still valid, else the nearest. Exploring (main hand only) or on your turn in combat;
// the off hand needs what OffHandAttackCommand needs. Moving into a monster still attacks it
// straight away, and AttackCommand still takes an explicit or the nearest target.
struct TargetAttackCommand {
    Hand hand = Hand::Main;
};

// While targeting: select the next / previous valid target (nearest first, wrapping around).
// The log names it with its HP.
struct NextTargetCommand {};
struct PreviousTargetCommand {};

// While targeting: carry out the action on the selected target, which becomes the last target.
struct ConfirmTargetCommand {};

// While targeting: back out; nothing is spent and the last target stays as it was.
// While targeting, every other command but PauseCommand is ignored, and time stands still.
struct CancelTargetingCommand {};

// Exploring: take this floor's short rest, spending up to `hitDice` hit dice one at a time (each
// heals d<class hit die> + CON modifier, at least 0); without a number, dice are spent until HP is
// full or none are left. Spending none still rests (short-rest resources recharge). Refused (with
// a log line) while any monster is aware of you, outside exploration, or if this floor's rest
// has been taken. One per floor; descending (a long rest) gives a new one.
struct ShortRestCommand {
    std::optional<int> hitDice;
};

// Fighter: adopt Fighting Style `styleId` (Entities/FightingStyle.h: "archery", "defense",
// "dueling", "great_weapon"). A one-time choice for characters with the Fighting Style feature
// (PlayerStats::choosingFightingStyle); refused with a log line otherwise. Free, at any time.
struct ChooseFightingStyleCommand {
    std::string styleId;
};

// Fighter: Second Wind heals 1d10 + fighter level (1 use per short rest). In combat it takes your
// bonus action, on your turn; exploring, it is free. Refused with a log line without the feature,
// with no use left, or at full health.
struct SecondWindCommand {};

// Fighter: Action Surge gives one extra action this turn (1 use per short rest, 2 from level 17;
// at most once a turn). Combat, on your turn only.
struct ActionSurgeCommand {};

// Cast spell `spellId` (Snapshot::spellcasting->spells[i].id). Exploring or on your turn in
// combat (costing the action, or the bonus action for a bonus-action spell); a levelled spell
// spends the lowest slot of its level or higher, a cantrip nothing. A spell at a creature opens
// targeting (an area spell always does, to show what it will catch); exploring, it starts combat
// (Combat/Targeting.h). Healing spells go on yourself at once. Refused, with a log line, for a
// spell you can't cast, with no slot left, or with the action already used.
struct CastSpellCommand {
    std::string spellId;
};

// Channel Divinity: Turn Undead (Cleric). Every undead monster within 30 ft (6 squares) in line
// of sight makes a WIS save against your spell save DC; on a failure it is turned: it flees and
// won't attack for 10 rounds or until it takes damage. Costs one Channel Divinity use and your
// action; exploring, it starts combat. Refused, spending nothing, without undead in range.
struct TurnUndeadCommand {};

using Command = std::variant<
    MoveCommand,
    StopMovingCommand,
    PauseCommand,
    DescendCommand,
    AttackCommand,
    EndTurnCommand,
    ChooseClassCommand,
    ChooseRaceCommand,
    ConfirmCharacterCommand,
    PickUpCommand,
    UseItemCommand,
    DropItemCommand,
    EquipCommand,
    UnequipCommand,
    DropEquippedCommand,
    OffHandAttackCommand,
    ImproveAbilitiesCommand,
    BuyCommand,
    SellCommand,
    LeaveMerchantCommand,
    CunningActionCommand,
    ShortRestCommand,
    TargetAttackCommand,
    NextTargetCommand,
    PreviousTargetCommand,
    ConfirmTargetCommand,
    CancelTargetingCommand,
    ChooseFightingStyleCommand,
    SecondWindCommand,
    ActionSurgeCommand,
    CastSpellCommand,
    TurnUndeadCommand>;

} // namespace dungeon
