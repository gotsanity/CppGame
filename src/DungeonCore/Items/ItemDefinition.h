#pragma once

#include "Core/DamageType.h"
#include "Core/Dice.h"

#include <cstddef>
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

// A ranged weapon (5e "ammunition"): how far it shoots and what each shot uses up.
// JSON: "ranged": { "range": 80, "ammo": "arrow" } (range in feet).
struct RangedStats {
    int rangeFeet = 80;       // the normal range; 5 ft = one square (long range isn't modelled)
    std::string ammo;         // item id of the ammunition (an inventory stack)
    std::size_t ammoItem = 0; // index of `ammo` in ContentSet::items (resolved on load)
};

// A weapon's 5e stats. JSON: "weapon": { "damage": "1d8", "properties": ["finesse", "light",
// "heavy", "twoHanded", "reach"], "versatile": "1d10", "ranged": {...} }; all but damage are
// optional. A "weapon" item without the section is an improvised weapon (1d4, no properties).
struct WeaponStats {
    DiceExpression damage{1, 4, 0};
    DamageType damageType = DamageType::Bludgeoning; // JSON "damageType": "slashing" (default bludgeoning)
    bool finesse = false;   // attack and damage use the better of STR and DEX
    bool light = false;     // can go in the off hand, for a bonus-action attack
    bool heavy = false;     // a Small wielder attacks with disadvantage
    bool twoHanded = false; // needs the off hand empty
    bool reach = false;     // reaches 2 squares instead of 1
    std::optional<DiceExpression> versatile; // the die it uses while the off hand is empty
    std::optional<RangedStats> ranged;       // a ranged weapon: DEX, its range, one ammo a shot
};

// The 5e armour categories: how much of the DEX modifier counts towards AC.
enum class ArmourCategory {
    Light,  // all of it
    Medium, // at most +2
    Heavy,  // none
    Shield, // held in the off hand: adds its bonus on top
};

// Body armour or a shield. JSON: "armour": { "category": "medium", "baseArmourClass": 14 };
// a shield: "armour": { "category": "shield", "armourClassBonus": 2 } (the bonus defaults to 2).
struct ArmourStats {
    ArmourCategory category = ArmourCategory::Light;
    int armourClass = 11; // body armour: its base AC; a shield: the bonus it adds
};

// One item type from items.json. Items in the inventory or on the floor (Items/Item.h) refer to
// it by index into ContentSet::items.
//
// Equipment stats are optional sub-structs parsed from optional JSON sections ("weapon",
// "armour"). Magic (a +N and properties) is rolled per instance and lives on the Item
// (Items/Item.h, Items/MagicItems.h); property definitions are in properties.json.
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
    std::optional<WeaponStats> weapon; // set for every "weapon" item
    std::optional<ArmourStats> armour; // set for every "armour" and "shield" item
    // Scrolls: the spell written on it (index into ContentSet::spells; JSON "spell": "<spell id>").
    // A Wizard copies it into its spellbook (Game/GameWizard.cpp).
    std::optional<std::size_t> spell;
};

} // namespace dungeon
