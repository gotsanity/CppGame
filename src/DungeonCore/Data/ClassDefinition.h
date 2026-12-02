#pragma once

#include "Core/Abilities.h"
#include "Entities/ClassFeature.h"
#include "Entities/PlayerCharacter.h"

#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// Body armour as a class starts with it. AC = baseArmourClass + DEX modifier, capped at
// maxDexterityBonus when there is one (5e: light armour has no cap, medium caps at +2, heavy
// armour ignores DEX, i.e. a cap of 0).
struct StartingArmour {
    std::string name;
    int baseArmourClass = 10;
    std::optional<int> maxDexterityBonus;
};

struct StartingShield {
    std::string name = "Shield";
    int armourClassBonus = 2;
};

// What a class starts with (classes.json "startingGear"). Kept as plain data so the items
// ticket can map each piece onto a real item definition.
struct StartingGear {
    Weapon weapon;
    std::optional<StartingArmour> armour; // none: AC 10 + DEX modifier
    std::optional<StartingShield> shield;
    std::vector<std::string> items; // everything else carried (packs, tools, spellbook, ...)
};

// One playable class from classes.json.
struct ClassDefinition {
    std::string id;   // unique key, e.g. "fighter"
    std::string name; // shown to the player, e.g. "Fighter"
    int hitDie = 8;   // sides: level 1 HP = hitDie + CON modifier; later levels roll it
    std::vector<Ability> savingThrows; // the saves the class is proficient in
    StartingGear startingGear;
    // Optional (classes.json "features"): what the class unlocks and at which level. Level-1
    // features come with the new character; later ones with the level-up (Entities/Levelling.h).
    std::vector<ClassFeature> features;
};

} // namespace dungeon
