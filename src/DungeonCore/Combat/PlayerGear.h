#pragma once

#include "Combat/Attack.h"
#include "Entities/PlayerCharacter.h"
#include "Items/ItemDefinition.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// The one place the player's AC and weapon attacks are worked out from abilities and equipment.
// `items` is always ContentSet::items, which the character's equipped Items index into.
// Magic items (#21) extend these two functions with the bonuses on the Item instances.

// 5e AC: body armour's base + the DEX modifier (light: all of it, medium: at most +2, heavy:
// none); without body armour, unarmouredArmourClass + DEX. A shield in the off hand adds its
// bonus (+2).
int playerArmourClass(const PlayerCharacter& character, const std::vector<ItemDefinition>& items);

enum class Hand {
    Main, // the Attack action
    Off,  // the bonus-action attack with a light weapon in the off hand
};

// One weapon attack the player can make, ready to resolve.
struct PlayerWeaponAttack {
    std::string weaponName; // "Longsword", or the unarmed attack's name with an empty main hand
    AttackProfile profile;
    // How far it reaches, in squares (grid distance): 1 for melee, 2 with reach, a ranged
    // weapon's range in feet / 5.
    int reach = 1;
    bool ranged = false;
    bool finesse = false; // a finesse weapon (Sneak Attack needs finesse or ranged)
    std::optional<std::size_t> ammoItem; // ranged: the item (ContentSet::items) each shot uses up
    std::string ammoName;                // ranged: its name, for "You have no arrows left."
};

// The attack with the weapon in `hand`, 5e-style: d20 + ability modifier + proficiency to hit,
// weapon dice + the same modifier for damage, where the ability is
//   - DEX for a ranged weapon; the better of STR and DEX for a finesse weapon; else STR
//     (the unarmed attack uses its own ability);
// and
//   - a versatile weapon in the main hand uses its larger die while the off hand is empty;
//   - the off-hand attack adds no positive ability modifier to damage (a negative one still counts);
//   - a heavy weapon in a Small character's hands attacks with disadvantage;
//   - the racial trait's rerollNaturalOnes (Halfling Lucky) carries onto every attack.
// The player is proficient with every weapon. `hand` == Off needs a weapon in the off hand
// (see offHandAttackProblem).
PlayerWeaponAttack playerWeaponAttack(
    const PlayerCharacter& character, const std::vector<ItemDefinition>& items, Hand hand = Hand::Main);

// Why the player can't make an off-hand attack right now ("" when they can): two-weapon
// fighting needs a light melee weapon in each hand.
std::string offHandAttackProblem(const PlayerCharacter& character, const std::vector<ItemDefinition>& items);

} // namespace dungeon
