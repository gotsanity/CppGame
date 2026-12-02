#pragma once

#include "Core/Abilities.h"
#include "Data/SpellDefinition.h"
#include "Core/Skills.h"
#include "Entities/ClassFeature.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// Some of one item a class starts with in its pack.
struct StartingItem {
    std::size_t item = 0; // index into ContentSet::items
    int quantity = 1;
};

// What a class starts with (classes.json "startingGear"), as real items from items.json:
//   "startingGear": { "equip": ["longsword", "chain-mail", "shield"],
//                     "items": [ { "item": "crossbow-bolt", "quantity": 20 }, ... ] }
struct StartingGear {
    // Worn and wielded from the start, each in its default slot (Items/Equipment.h), in order.
    std::vector<std::size_t> equipped; // indices into ContentSet::items
    std::vector<StartingItem> items;   // carried in the inventory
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
    // Optional (classes.json "spellcasting"): casters only (Data/SpellDefinition.h).
    std::optional<ClassSpellcasting> spellcasting;
    // Optional (classes.json "skills", "expertise"): the skills the class is proficient in, and
    // which of them get Expertise by default (a character may choose others at creation, as many
    // as listed here).
    std::vector<Skill> skillProficiencies;
    std::vector<Skill> expertise;
};

} // namespace dungeon
