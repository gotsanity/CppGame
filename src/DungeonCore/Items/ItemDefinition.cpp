#include "Items/ItemDefinition.h"

#include <array>
#include <utility>

namespace dungeon {

namespace {

constexpr std::array<std::pair<ItemKind, std::string_view>, 9> kindNames{{
    {ItemKind::Consumable, "consumable"},
    {ItemKind::Weapon, "weapon"},
    {ItemKind::Armour, "armour"},
    {ItemKind::Shield, "shield"},
    {ItemKind::Cloak, "cloak"},
    {ItemKind::Amulet, "amulet"},
    {ItemKind::Ring, "ring"},
    {ItemKind::Scroll, "scroll"},
    {ItemKind::Misc, "misc"},
}};

} // namespace

std::optional<ItemKind> itemKindFromName(std::string_view name)
{
    for (const auto& [kind, kindName] : kindNames) {
        if (kindName == name) {
            return kind;
        }
    }
    return std::nullopt;
}

std::string_view nameOf(ItemKind kind)
{
    for (const auto& [candidate, kindName] : kindNames) {
        if (candidate == kind) {
            return kindName;
        }
    }
    return "misc";
}

} // namespace dungeon
