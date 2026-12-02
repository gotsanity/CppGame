#pragma once

#include <optional>
#include <string_view>

namespace dungeon {

// The 5e damage types. Monster attacks name one in monsters.json ("damageType": "poison"), and a
// racial trait can resist some ("resistances": ["poison"]).
enum class DamageType {
    Acid,
    Bludgeoning,
    Cold,
    Fire,
    Force,
    Lightning,
    Necrotic,
    Piercing,
    Poison,
    Psychic,
    Radiant,
    Slashing,
    Thunder,
};

// The lower-case JSON / log name, e.g. "poison".
std::string_view toString(DamageType type);
// The type named `name` (as toString gives it), or nothing for an unknown name.
std::optional<DamageType> parseDamageType(std::string_view name);

} // namespace dungeon
