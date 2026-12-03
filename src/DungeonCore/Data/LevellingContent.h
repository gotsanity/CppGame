#pragma once

// Parsers for levelling data, used by Data/ContentLoader.cpp.

#include "Data/JsonFields.h"
#include "Data/LevellingTable.h"
#include "Data/MonsterDefinition.h"
#include "Game/Settings.h"

#include <optional>
#include <string_view>
#include <vector>

namespace dungeon {

// "1/8", "1/4", "1/2" or a whole number 0-30; nullopt for anything else.
std::optional<ChallengeRating> challengeRatingFromText(std::string_view text);

// levelling.json: { "experienceThresholds": [0, 300, ...] (starts at 0, strictly increasing),
//   "experienceByChallengeRating": { "<cr>": xp, ... }, "abilityScoreImprovementLevels": [4, ...] }
// Every monster's CR must have an XP entry.
LevellingTable parseLevellingTable(const JsonFields& fields, const std::vector<MonsterDefinition>& monsters);

// config.json "levelling": { "hitPoints": "average" | "roll", "abilityScoreMaximum": 20,
//   "pastTable": { "experiencePerLevel", "hitPointsPerLevel", "abilityIncreaseEveryLevels" } }
// Every field is optional; missing ones keep the LevellingSettings defaults.
LevellingSettings parseLevellingSettings(const JsonFields& fields);

} // namespace dungeon
