#pragma once

#include "Entities/PlayerCharacter.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dungeon {

// Fighting Style (5e Fighter, level 1): a one-time choice of combat specialty. Characters with
// the "fighting_style" class feature choose one; the chosen style is then held as a class feature
// of its own (its `featureId`), so the rules that apply it (Combat/PlayerGear.cpp) only ask
// PlayerCharacter::hasFeature.
struct FightingStyleOption {
    std::string_view id;        // what ChooseFightingStyleCommand names, e.g. "defense"
    std::string_view name;      // "Defense"
    std::string_view featureId; // the class feature it grants, e.g. "fighting_style_defense"
    std::string_view description;
};

namespace fighting_style {
inline constexpr std::string_view choice = "fighting_style"; // the class feature that offers the choice
inline constexpr std::string_view archery = "fighting_style_archery";
inline constexpr std::string_view defense = "fighting_style_defense";
inline constexpr std::string_view dueling = "fighting_style_dueling";
inline constexpr std::string_view greatWeapon = "fighting_style_great_weapon";
} // namespace fighting_style

// Every style on offer, in menu order: Archery, Defense, Dueling, Great Weapon Fighting.
std::span<const FightingStyleOption> fightingStyles();

// The style the character has chosen, if any.
const FightingStyleOption* chosenFightingStyle(const PlayerCharacter& character);

// True while the character has the Fighting Style feature but hasn't chosen a style yet.
bool canChooseFightingStyle(const PlayerCharacter& character);

// Adopts style `id`. Refused (the reason returned, nothing changed) for an unknown id, for a
// character without the feature, or once a style has been chosen (5e: the choice is permanent).
std::optional<std::string> chooseFightingStyle(PlayerCharacter& character, std::string_view id);

} // namespace dungeon
