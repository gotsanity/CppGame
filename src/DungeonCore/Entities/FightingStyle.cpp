#include "Entities/FightingStyle.h"

#include <algorithm>
#include <array>

namespace dungeon {

namespace {

constexpr std::array<FightingStyleOption, 4> styles{{
    {"archery", "Archery", fighting_style::archery, "+2 to hit with ranged weapons."},
    {"defense", "Defense", fighting_style::defense, "+1 AC while wearing armour."},
    {"dueling", "Dueling", fighting_style::dueling,
        "+2 damage with a melee weapon in one hand and no other weapon."},
    {"great_weapon", "Great Weapon Fighting", fighting_style::greatWeapon,
        "Reroll 1s and 2s on damage dice with a melee weapon held in two hands."},
}};

} // namespace

std::span<const FightingStyleOption> fightingStyles()
{
    return styles;
}

const FightingStyleOption* chosenFightingStyle(const PlayerCharacter& character)
{
    const auto found = std::find_if(styles.begin(), styles.end(),
        [&](const FightingStyleOption& style) { return character.hasFeature(style.featureId); });
    return found == styles.end() ? nullptr : &*found;
}

bool canChooseFightingStyle(const PlayerCharacter& character)
{
    return character.hasFeature(fighting_style::choice) && chosenFightingStyle(character) == nullptr;
}

std::optional<std::string> chooseFightingStyle(PlayerCharacter& character, std::string_view id)
{
    const auto found =
        std::find_if(styles.begin(), styles.end(), [&](const FightingStyleOption& style) { return style.id == id; });
    if (found == styles.end()) {
        return "There is no fighting style called \"" + std::string{id} + "\".";
    }
    if (const FightingStyleOption* chosen = chosenFightingStyle(character)) {
        return "You have already chosen the " + std::string{chosen->name} + " fighting style.";
    }
    if (!character.hasFeature(fighting_style::choice)) {
        return "You have no fighting style to choose.";
    }
    character.features.push_back(
        ClassFeature{character.level, std::string{found->featureId}, "Fighting Style: " + std::string{found->name}});
    return std::nullopt;
}

} // namespace dungeon
