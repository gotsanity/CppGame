#pragma once

#include "Core/DamageType.h"
#include "Core/Dice.h"
#include "Items/ItemDefinition.h"

#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// Extra damage a weapon deals on every hit (Flaming: 1d6 fire). Doubled dice on a critical.
struct OnHitDamage {
    DiceExpression dice;
    DamageType type = DamageType::Fire;
};

// What a magic property does while its item is equipped. One field per effect type; a property
// may have several. JSON: "effect": { "onHitDamage": { "dice": "1d6", "type": "fire" },
// "lifeStealPercent": 50, "speedBonus": 10, "armourClassBonus": 1, "resistances": ["fire"] }.
struct PropertyEffect {
    std::optional<OnHitDamage> onHitDamage; // weapons only: extra damage on a hit
    int lifeStealPercent = 0;               // weapons only: heal this % of the damage a hit deals
    int speedBonus = 0;                     // feet added to the player's combat speed
    int armourClassBonus = 0;               // added to the player's AC
    std::vector<DamageType> resistances;    // damage types the wearer resists (halved)
};

// One magic property from properties.json (Flaming, Vampiric, Swift, ...). Items carry them by
// index into ContentSet::properties (Item::properties).
struct PropertyDefinition {
    std::string id;   // unique key, e.g. "flaming"
    std::string name; // shown in item names, e.g. "Flaming"
    std::vector<ItemKind> kinds; // which kinds of item can carry it
    int minDepth = 1; // loot and merchant stock only roll it from this depth on (rarer = deeper)
    int weight = 1;   // how likely, relative to the other eligible properties
    int value = 0;    // gold it adds to the item's price
    PropertyEffect effect;

    bool allowedOn(ItemKind kind) const;
};

// What a property does, in words: "+1d6 fire damage on a hit", "you regain 50% of the damage
// it deals", "+10 ft speed in combat", "+1 AC", "resistance to fire" (joined by ", ").
std::string describeEffect(const PropertyEffect& effect);

} // namespace dungeon
