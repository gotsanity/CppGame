#pragma once

#include "Items/Item.h"
#include "Items/ItemDefinition.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dungeon {

// Where worn or wielded gear goes. The order is the stats panel's order.
enum class EquipmentSlot {
    MainHand,
    OffHand, // a shield, or a light weapon for two-weapon fighting
    Armour,
    Cloak,
    Amulet,
    Ring1,
    Ring2,
};

inline constexpr std::size_t equipmentSlotCount = 7;
inline constexpr std::array<EquipmentSlot, equipmentSlotCount> allEquipmentSlots{
    EquipmentSlot::MainHand, EquipmentSlot::OffHand, EquipmentSlot::Armour, EquipmentSlot::Cloak,
    EquipmentSlot::Amulet, EquipmentSlot::Ring1, EquipmentSlot::Ring2,
};

// "Main hand", "Off hand", "Armour", "Cloak", "Amulet", "Ring", "Ring".
std::string_view nameOf(EquipmentSlot slot);

// What the player wears and wields: at most one item per slot. Items here are out of the
// inventory (they don't take its slots).
struct Equipment {
    std::array<std::optional<Item>, equipmentSlotCount> slots;

    const std::optional<Item>& in(EquipmentSlot slot) const { return slots[static_cast<std::size_t>(slot)]; }
    std::optional<Item>& in(EquipmentSlot slot) { return slots[static_cast<std::size_t>(slot)]; }
};

// Where an item goes when no slot is named: a weapon in the main hand, a shield in the off
// hand, armour, cloak and amulet in theirs, a ring in the first empty ring slot (the first one
// if both are taken). nullopt for things that can't be equipped (potions, scrolls, ammo, ...).
std::optional<EquipmentSlot> defaultSlotFor(const ItemDefinition& item, const Equipment& equipment);

// Why `item` can't go in `slot` given what else is worn ("" when it can). Any item already in
// `slot` is about to be swapped out, so it doesn't count. The checks (5e):
//   - each slot takes its own kind: weapons in a hand, a shield only in the off hand, ...;
//   - the off hand takes a shield or a light melee weapon (the off-hand attack also needs a
//     light melee weapon in the main hand; that is checked when attacking);
//   - a two-handed weapon needs the off hand empty, and nothing goes in the off hand beside one.
// `items` is ContentSet::items, which the Items in `equipment` index into.
std::string equipProblem(const ItemDefinition& item, EquipmentSlot slot, const Equipment& equipment,
    const std::vector<ItemDefinition>& items);

} // namespace dungeon
