#pragma once

#include <string>

namespace dungeon {

// A class feature a character gains at a level (classes.json "features": [{ "level", "id",
// "name" }]). Rules code asks PlayerCharacter::hasFeature(id) ("second_wind", "sneak_attack");
// how a feature scales with level is up to the code that uses it.
struct ClassFeature {
    int level = 1;
    std::string id;   // what rules code checks for
    std::string name; // shown to the player, e.g. "Action Surge"
};

} // namespace dungeon
