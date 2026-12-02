#pragma once

#include "Combat/Attack.h"
#include "Entities/PlayerCharacter.h"
#include "Core/DamageType.h"
#include "Items/ItemDefinition.h"
#include "Items/MagicProperty.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// The one place the player's AC, speed, resistances and weapon attacks are worked out from
// abilities and equipment. `items` is always ContentSet::items, which the character's equipped
// Items index into; `properties` is ContentSet::properties, which their magic properties index
// into (left empty, equipped items' properties are ignored).

// 5e AC: body armour's base + the DEX modifier (light: all of it, medium: at most +2, heavy:
// none); without body armour, unarmouredArmourClass + DEX. A shield in the off hand adds its
// bonus (+2). Magic: worn armour's and the shield's +N add to AC, as does every equipped item's
// armourClassBonus property (a cloak of Warding).
int playerArmourClass(const PlayerCharacter& character, const std::vector<ItemDefinition>& items,
    const std::vector<PropertyDefinition>& properties = {});

// The player's combat speed in feet: the character's speed + every equipped item's speedBonus
// property (Swift).
int playerSpeed(const PlayerCharacter& character, const std::vector<PropertyDefinition>& properties);

// The damage types the player resists: the racial trait's + every equipped item's resistances.
std::vector<DamageType> playerResistances(
    const PlayerCharacter& character, const std::vector<PropertyDefinition>& properties);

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
    // The weapon's magic properties that act on a hit, in property order.
    struct OnHit {
        std::string property; // "Flaming"
        OnHitDamage damage;
    };
    std::vector<OnHit> onHitDamage;
    // Vampiric: on a hit, the player regains this % of the damage dealt (the sum over properties).
    int lifeStealPercent = 0;
};

// The attack with the weapon in `hand`, 5e-style: d20 + ability modifier + proficiency to hit,
// weapon dice + the same modifier for damage, where the ability is
//   - DEX for a ranged weapon; the better of STR and DEX for a finesse weapon; else STR
//     (the unarmed attack uses its own ability);
// and
//   - a versatile weapon in the main hand uses its larger die while the off hand is empty;
//   - the off-hand attack adds no positive ability modifier to damage (a negative one still counts);
//   - a heavy weapon in a Small character's hands attacks with disadvantage;
//   - the racial trait's rerollNaturalOnes (Halfling Lucky) carries onto every attack;
//   - a magic weapon's +N adds to hit and to damage (either hand); its onHitDamage and
//     lifeStealPercent properties are listed for the caller to apply on a hit.
// The player is proficient with every weapon. `hand` == Off needs a weapon in the off hand
// (see offHandAttackProblem).
PlayerWeaponAttack playerWeaponAttack(const PlayerCharacter& character, const std::vector<ItemDefinition>& items,
    Hand hand = Hand::Main, const std::vector<PropertyDefinition>& properties = {});

// Why the player can't make an off-hand attack right now ("" when they can): two-weapon
// fighting needs a light melee weapon in each hand.
std::string offHandAttackProblem(const PlayerCharacter& character, const std::vector<ItemDefinition>& items);

} // namespace dungeon
