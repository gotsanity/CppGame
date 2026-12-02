#pragma once

#include "Core/Dice.h"

#include <optional>
#include <string>
#include <string_view>

namespace dungeon {

// What sort of thing an item is. Decides what can be done with it: consumables are used up,
// gear goes in an equipment slot (equipment ticket), scrolls are read or copied (spells ticket).
enum class ItemKind {
    Consumable,
    Weapon,
    Armour,
    Shield,
    Cloak,
    Amulet,
    Ring,
    Scroll,
    Misc,
};

// The JSON name of a kind ("consumable", "weapon", ...); nullopt for an unknown name.
std::optional<ItemKind> itemKindFromName(std::string_view name);
std::string_view nameOf(ItemKind kind);

// What using a consumable does. One field per effect type; JSON: "effect": { "heal": "2d4+2" }.
// Later effects (cure, buff, cast a spell) add optional fields here.
struct ItemEffect {
    std::optional<DiceExpression> heal; // regain this many hit points (up to the maximum)
};

// One item type from items.json. Items in the inventory or on the floor (Items/Item.h) refer to
// it by index into ContentSet::items.
//
// Extension points: equipment (weapon dice and properties, armour AC and DEX cap, slot) and
// magic properties add optional sub-structs here (e.g. std::optional<WeaponStats> weapon),
// parsed from optional JSON sections, so existing item data keeps loading unchanged.
struct ItemDefinition {
    std::string id;   // unique key, e.g. "potion-of-healing"
    std::string name; // shown in the inventory and the log, e.g. "Potion of Healing"
    char glyph = '?'; // drawn on the map
    ItemKind kind = ItemKind::Misc;
    // Identical items share one inventory slot. Defaults to true for consumables and scrolls,
    // false for everything else; "stackable" in JSON overrides it.
    bool stackable = false;
    int value = 0; // price in gold (the merchant)
    std::optional<ItemEffect> effect; // consumables: what using one does
};

} // namespace dungeon
