#include "Core/DamageType.h"

#include <array>
#include <utility>

namespace dungeon {

namespace {

constexpr std::array<std::pair<DamageType, std::string_view>, 13> names{{
    {DamageType::Acid, "acid"},
    {DamageType::Bludgeoning, "bludgeoning"},
    {DamageType::Cold, "cold"},
    {DamageType::Fire, "fire"},
    {DamageType::Force, "force"},
    {DamageType::Lightning, "lightning"},
    {DamageType::Necrotic, "necrotic"},
    {DamageType::Piercing, "piercing"},
    {DamageType::Poison, "poison"},
    {DamageType::Psychic, "psychic"},
    {DamageType::Radiant, "radiant"},
    {DamageType::Slashing, "slashing"},
    {DamageType::Thunder, "thunder"},
}};

} // namespace

std::string_view toString(DamageType type)
{
    for (const auto& [value, name] : names) {
        if (value == type) {
            return name;
        }
    }
    return "unknown";
}

std::optional<DamageType> parseDamageType(std::string_view name)
{
    for (const auto& [value, text] : names) {
        if (text == name) {
            return value;
        }
    }
    return std::nullopt;
}

} // namespace dungeon
