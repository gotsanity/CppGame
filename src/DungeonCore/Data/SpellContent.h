#pragma once

// Parsers for spells.json and the classes.json "spellcasting" section, used by
// Data/ContentLoader.cpp.

#include "Data/JsonFields.h"
#include "Data/SpellDefinition.h"

#include <map>
#include <string>
#include <vector>

namespace dungeon {

// Slot tables by name ("full": the 5e full-caster table).
using SpellSlotTables = std::map<std::string, std::vector<SpellSlots>, std::less<>>;

struct SpellContent {
    std::vector<SpellDefinition> spells;
    SpellSlotTables slotTables;
};

// spells.json:
// { "slotTables": { "<name>": [ { "level": 1, "slots": [2] }, { "level": 2, "slots": [3] },
//                               { "level": 3, "slots": [4, 2] }, ... ] },   (levels 1, 2, 3, ... in order)
//   "spells": [ { "id", "name", "level": 0-3, "classes": ["cleric"],
//                 "castingTime"?: "action" | "bonusAction",
//                 "target"?: "creature" | "self",            (default creature)
//                 "range": <feet>,                            (creature spells; 5 = touch)
//                 "area"?: "none" | "3x3",                    (3x3 needs a saving throw)
//                 "resolution": "attack" | "save" | "automatic",
//                 "save"?: { "ability": "dex", "onSuccess": "half" | "none" },   (for "save")
//                 "effect": "damage" | "healing",             (healing: self, automatic)
//                 "dice": "8d6", "damageType"?: "fire",
//                 "addAbilityModifier"?: false, "darts"?: 1, "cantripScaling"?: false,
//                 "description"?: "..." }, ... ] }
SpellContent parseSpells(const JsonFields& fields);

// classes.json "spellcasting": { "ability": "wis", "slots": "<slot table name>",
//                                "spellList": "class" | "known",
//                                "startingSpells"?: ["<spell id>", ...] }   ("known" only)
ClassSpellcasting parseClassSpellcasting(
    const JsonFields& fields, const SpellSlotTables& tables, const std::vector<SpellDefinition>& spells);

} // namespace dungeon
