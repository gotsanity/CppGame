#include "Items/Equipment.h"

namespace dungeon {

std::string_view nameOf(EquipmentSlot slot)
{
    switch (slot) {
    case EquipmentSlot::MainHand: return "Main hand";
    case EquipmentSlot::OffHand: return "Off hand";
    case EquipmentSlot::Armour: return "Armour";
    case EquipmentSlot::Cloak: return "Cloak";
    case EquipmentSlot::Amulet: return "Amulet";
    case EquipmentSlot::Ring1: return "Ring";
    case EquipmentSlot::Ring2: return "Ring";
    }
    return "?";
}

std::optional<EquipmentSlot> defaultSlotFor(const ItemDefinition& item, const Equipment& equipment)
{
    switch (item.kind) {
    case ItemKind::Weapon: return EquipmentSlot::MainHand;
    case ItemKind::Shield: return EquipmentSlot::OffHand;
    case ItemKind::Armour: return EquipmentSlot::Armour;
    case ItemKind::Cloak: return EquipmentSlot::Cloak;
    case ItemKind::Amulet: return EquipmentSlot::Amulet;
    case ItemKind::Ring:
        return equipment.in(EquipmentSlot::Ring1) && !equipment.in(EquipmentSlot::Ring2) ? EquipmentSlot::Ring2
                                                                                          : EquipmentSlot::Ring1;
    case ItemKind::Consumable:
    case ItemKind::Scroll:
    case ItemKind::Misc: return std::nullopt;
    }
    return std::nullopt;
}

namespace {

bool isTwoHanded(const ItemDefinition& item)
{
    return item.weapon && item.weapon->twoHanded;
}

bool fitsSlot(const ItemDefinition& item, EquipmentSlot slot)
{
    switch (slot) {
    case EquipmentSlot::MainHand: return item.kind == ItemKind::Weapon;
    case EquipmentSlot::OffHand: return item.kind == ItemKind::Weapon || item.kind == ItemKind::Shield;
    case EquipmentSlot::Armour: return item.kind == ItemKind::Armour;
    case EquipmentSlot::Cloak: return item.kind == ItemKind::Cloak;
    case EquipmentSlot::Amulet: return item.kind == ItemKind::Amulet;
    case EquipmentSlot::Ring1:
    case EquipmentSlot::Ring2: return item.kind == ItemKind::Ring;
    }
    return false;
}

} // namespace

std::string equipProblem(const ItemDefinition& item, EquipmentSlot slot, const Equipment& equipment,
    const std::vector<ItemDefinition>& items)
{
    if (!fitsSlot(item, slot)) {
        return "The " + item.name + " doesn't go in the " + std::string{nameOf(slot)} + " slot.";
    }
    if (slot == EquipmentSlot::OffHand && item.kind == ItemKind::Weapon
        && !(item.weapon && item.weapon->light && !item.weapon->ranged)) {
        return "Only a light melee weapon can be held in the off hand.";
    }
    if (slot == EquipmentSlot::MainHand && isTwoHanded(item) && equipment.in(EquipmentSlot::OffHand)) {
        return "The " + item.name + " needs both hands: empty your off hand first.";
    }
    if (slot == EquipmentSlot::OffHand) {
        const std::optional<Item>& mainHand = equipment.in(EquipmentSlot::MainHand);
        if (mainHand && isTwoHanded(items[mainHand->definition])) {
            return "Your " + items[mainHand->definition].name + " needs both hands.";
        }
    }
    return {};
}

} // namespace dungeon
