#pragma once

#include "Game/Settings.h"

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
};

} // namespace dungeon
