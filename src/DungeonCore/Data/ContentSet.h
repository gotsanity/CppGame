#pragma once

#include "Data/ClassDefinition.h"
#include "Data/LevellingTable.h"
#include "Data/MonsterDefinition.h"
#include "Data/RaceDefinition.h"
#include "Data/SpellDefinition.h"
#include "Game/Settings.h"
#include "Items/ItemDefinition.h"
#include "Items/LootTable.h"
#include "Items/MagicProperty.h"
#include "Items/Merchant.h"

#include <vector>

namespace dungeon {

// Everything loaded from the JSON data files: tuning values plus typed definitions.
// A default-constructed ContentSet holds the default Settings and no definitions.
//
// To add a definition type (monsters, items, spells, classes, races, ...):
//   1. declare its struct in Data/ (e.g. Data/MonsterDefinition.h);
//   2. add a field here (e.g. std::vector<MonsterDefinition> monsters;);
//   3. parse it in Data/ContentLoader.cpp with a JsonFields reader (see Data/JsonFields.h),
//      which reports file + field on any error.
struct ContentSet {
    Settings settings; // from config.json
    std::vector<MonsterDefinition> monsters; // from monsters.json (optional file)
    std::vector<ClassDefinition> classes; // from classes.json (optional file)
    std::vector<RaceDefinition> races;    // from races.json (optional file)
    std::vector<ItemDefinition> items; // from items.json (optional file)
    std::vector<PropertyDefinition> properties; // from properties.json (optional file; magic item properties)
    LootTables loot; // from loot.json (optional file; without it monsters drop nothing)
    LevellingTable levelling; // from levelling.json (optional file; without it nobody levels up)
    std::vector<SpellDefinition> spells; // from spells.json (optional file; without it nobody casts)
    MerchantWares merchant; // from merchant.json (optional file; without it the merchant sells nothing)
};

} // namespace dungeon
