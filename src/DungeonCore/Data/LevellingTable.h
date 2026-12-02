#pragma once

#include "Data/MonsterDefinition.h"

#include <map>
#include <vector>

namespace dungeon {

// The 5e levelling tables, from levelling.json. Empty (no levelling.json) means kills give no
// XP and nobody levels up. Past the last threshold, levels follow LevellingSettings (config.json).
struct LevellingTable {
    // experienceThresholds[i] is the total XP needed to reach level i + 1 (so [0] is 0, level 1).
    // The 5e table has 20 entries; the last one is the top "table" level.
    std::vector<int> experienceThresholds;
    // XP for killing a monster, by its challenge rating in eighths (ChallengeRating::eighths).
    std::map<int, int> experienceByChallengeRating;
    // The levels that give an Ability Score Improvement (5e: 4, 8, 12, 16, 19).
    std::vector<int> abilityScoreImprovementLevels;

    bool empty() const { return experienceThresholds.empty(); }
    // The highest level the thresholds cover (20 for 5e); 0 when empty.
    int topLevel() const { return static_cast<int>(experienceThresholds.size()); }
    // XP for killing a monster of challenge rating `cr` (0 if the table doesn't list it).
    int experienceFor(ChallengeRating cr) const
    {
        const auto found = experienceByChallengeRating.find(cr.eighths);
        return found == experienceByChallengeRating.end() ? 0 : found->second;
    }
};

} // namespace dungeon
