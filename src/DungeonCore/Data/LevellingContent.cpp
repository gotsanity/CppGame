#include "Data/LevellingContent.h"

#include <algorithm>
#include <cstddef>
#include <string>

namespace dungeon {

std::optional<ChallengeRating> challengeRatingFromText(std::string_view text)
{
    if (text == "1/8") {
        return ChallengeRating{1};
    }
    if (text == "1/4") {
        return ChallengeRating{2};
    }
    if (text == "1/2") {
        return ChallengeRating{4};
    }
    constexpr int maxChallengeRating = 30;
    const bool digits = !text.empty() && text.size() <= 2
        && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
    if (!digits) {
        return std::nullopt;
    }
    const int whole = std::stoi(std::string{text});
    if (whole > maxChallengeRating) {
        return std::nullopt;
    }
    return ChallengeRating{whole * 8};
}

namespace {

std::string describeChallengeRating(ChallengeRating cr)
{
    switch (cr.eighths) {
    case 1: return "1/8";
    case 2: return "1/4";
    case 4: return "1/2";
    default: return std::to_string(cr.eighths / 8);
    }
}

std::vector<int> parseThresholds(const JsonFields& fields)
{
    const char* key = "experienceThresholds";
    std::vector<int> thresholds = fields.requiredIntArray(key);
    if (thresholds.size() < 2) {
        fields.fail(key, "must list at least levels 1 and 2");
    }
    if (thresholds.front() != 0) {
        fields.fail(key, "must start at 0 (level 1), got " + std::to_string(thresholds.front()));
    }
    for (std::size_t i = 1; i < thresholds.size(); ++i) {
        if (thresholds[i] <= thresholds[i - 1]) {
            fields.fail(std::string{key} + "[" + std::to_string(i) + "]",
                "must be more than the level before (" + std::to_string(thresholds[i - 1]) + "), got "
                    + std::to_string(thresholds[i]));
        }
    }
    return thresholds;
}

} // namespace

LevellingTable parseLevellingTable(const JsonFields& fields, const std::vector<MonsterDefinition>& monsters)
{
    LevellingTable table;
    table.experienceThresholds = parseThresholds(fields);

    const JsonFields byCr = fields.requiredObject("experienceByChallengeRating");
    for (const std::string& key : byCr.keys()) {
        const std::optional<ChallengeRating> cr = challengeRatingFromText(key);
        if (!cr) {
            byCr.fail(key, "is not a challenge rating (\"1/8\", \"1/4\", \"1/2\" or 0 to 30)");
        }
        const int experience = byCr.requiredInt(key);
        if (experience < 0) {
            byCr.fail(key, "must not be negative, got " + std::to_string(experience));
        }
        table.experienceByChallengeRating[cr->eighths] = experience;
    }
    for (const MonsterDefinition& monster : monsters) {
        if (!table.experienceByChallengeRating.contains(monster.challengeRating.eighths)) {
            fields.fail("experienceByChallengeRating", "has no XP for CR "
                    + describeChallengeRating(monster.challengeRating) + " (monster \"" + monster.id + "\")");
        }
    }

    const char* asiKey = "abilityScoreImprovementLevels";
    table.abilityScoreImprovementLevels = fields.requiredIntArray(asiKey);
    for (std::size_t i = 0; i < table.abilityScoreImprovementLevels.size(); ++i) {
        const int level = table.abilityScoreImprovementLevels[i];
        if (level < 2 || level > table.topLevel()) {
            fields.fail(std::string{asiKey} + "[" + std::to_string(i) + "]",
                "must be a level from 2 to " + std::to_string(table.topLevel()) + ", got " + std::to_string(level));
        }
    }
    return table;
}

LevellingSettings parseLevellingSettings(const JsonFields& fields)
{
    LevellingSettings settings;
    if (fields.has("hitPoints")) {
        const std::string method = fields.requiredString("hitPoints");
        if (method == "average") {
            settings.hitPoints = HitPointGain::Average;
        }
        else if (method == "roll") {
            settings.hitPoints = HitPointGain::Roll;
        }
        else {
            fields.fail("hitPoints", "expected \"average\" or \"roll\", got \"" + method + "\"");
        }
    }
    if (fields.has("abilityScoreMaximum")) {
        settings.abilityScoreMaximum = fields.requiredPositiveInt("abilityScoreMaximum");
    }
    if (fields.has("pastTable")) {
        const JsonFields past = fields.requiredObject("pastTable");
        LevellingSettings::PastTable& rewards = settings.pastTable;
        if (past.has("experiencePerLevel")) {
            rewards.experiencePerLevel = past.requiredPositiveInt("experiencePerLevel");
        }
        if (past.has("hitPointsPerLevel")) {
            rewards.hitPointsPerLevel = past.requiredInt("hitPointsPerLevel");
            if (rewards.hitPointsPerLevel < 0) {
                past.fail("hitPointsPerLevel", "must not be negative, got " + std::to_string(rewards.hitPointsPerLevel));
            }
        }
        if (past.has("abilityIncreaseEveryLevels")) {
            rewards.abilityIncreaseEveryLevels = past.requiredPositiveInt("abilityIncreaseEveryLevels");
        }
        if (past.has("extraSpellSlotEveryLevels")) {
            rewards.extraSpellSlotEveryLevels = past.requiredInt("extraSpellSlotEveryLevels");
            if (rewards.extraSpellSlotEveryLevels < 0) {
                past.fail("extraSpellSlotEveryLevels",
                    "must not be negative, got " + std::to_string(rewards.extraSpellSlotEveryLevels));
            }
        }
    }
    return settings;
}

} // namespace dungeon
