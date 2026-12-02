#include "Entities/Levelling.h"

#include "Entities/FighterFeatures.h"

#include "Entities/CharacterBuilder.h"

#include <algorithm>
#include <cassert>
#include <limits>

namespace dungeon {

namespace {

int& scoreRef(AbilityScores& scores, Ability ability)
{
    switch (ability) {
    case Ability::Strength: return scores.strength;
    case Ability::Dexterity: return scores.dexterity;
    case Ability::Constitution: return scores.constitution;
    case Ability::Intelligence: return scores.intelligence;
    case Ability::Wisdom: return scores.wisdom;
    case Ability::Charisma: return scores.charisma;
    }
    return scores.strength;
}

std::string withSign(int value)
{
    return value < 0 ? " - " + std::to_string(-value) : " + " + std::to_string(value);
}

} // namespace

const char* abilityShortName(Ability ability)
{
    switch (ability) {
    case Ability::Strength: return "STR";
    case Ability::Dexterity: return "DEX";
    case Ability::Constitution: return "CON";
    case Ability::Intelligence: return "INT";
    case Ability::Wisdom: return "WIS";
    case Ability::Charisma: return "CHA";
    }
    return "?";
}

int experienceForLevel(const LevellingTable& table, const LevellingSettings& settings, int level)
{
    assert(!table.empty());
    if (level <= 1) {
        return 0;
    }
    if (level <= table.topLevel()) {
        return table.experienceThresholds[static_cast<std::size_t>(level - 1)];
    }
    // Past the table: a fixed step per level, saturating rather than overflowing.
    const long long past = static_cast<long long>(level - table.topLevel()) * settings.pastTable.experiencePerLevel;
    const long long total = table.experienceThresholds.back() + past;
    return static_cast<int>(std::min<long long>(total, std::numeric_limits<int>::max()));
}

LevelUpGains gainLevel(PlayerCharacter& character, const LevellingTable& table, const LevellingSettings& settings,
    const ClassDefinition* characterClass, RandomSource& random)
{
    LevelUpGains gains;
    character.level += 1;
    gains.level = character.level;
    gains.hitDieSides = character.hitDie;

    const bool withinTable = character.level <= table.topLevel();
    if (withinTable) {
        const int constitution = abilityModifier(character.abilities, Ability::Constitution);
        int die = character.hitDie / 2 + 1;
        std::string how;
        if (settings.hitPoints == HitPointGain::Roll) {
            die = random.uniformInt(1, character.hitDie);
            how = "rolled ";
        }
        gains.hitPoints = std::max(1, die + constitution);
        gains.hitPointsDetail = how + std::to_string(die) + withSign(constitution) + " CON";

        const bool improvement = std::find(table.abilityScoreImprovementLevels.begin(),
                                     table.abilityScoreImprovementLevels.end(), character.level)
            != table.abilityScoreImprovementLevels.end();
        gains.abilityPoints = improvement ? 2 : 0;
    }
    else {
        gains.hitPoints = settings.pastTable.hitPointsPerLevel;
        const int levelsPast = character.level - table.topLevel();
        gains.abilityPoints = levelsPast % settings.pastTable.abilityIncreaseEveryLevels == 0 ? 1 : 0;
    }
    character.maxHitPoints += gains.hitPoints;
    character.hitPoints += gains.hitPoints;

    const int proficiency = proficiencyBonusForLevel(std::min(character.level, table.topLevel()));
    if (proficiency != character.proficiencyBonus) {
        character.proficiencyBonus = proficiency;
        gains.proficiencyBonus = proficiency;
    }
    if (gains.abilityPoints > 0) {
        character.pendingAbilityImprovements.push_back(gains.abilityPoints);
    }
    if (characterClass != nullptr) {
        for (const ClassFeature& feature : characterClass->features) {
            if (feature.level == character.level) {
                character.features.push_back(feature);
                gains.features.push_back(feature);
            }
        }
    }
    gains.spellSlots = updateClassResources(character, settings.pastTable.extraSpellSlotEveryLevels);
    grantFighterResources(character); // new features' uses, and uses that grow with level
    return gains;
}

std::string describeLevelUp(const LevelUpGains& gains)
{
    std::string text = "You reach level " + std::to_string(gains.level) + "! +" + std::to_string(gains.hitPoints)
        + " max HP";
    if (!gains.hitPointsDetail.empty()) {
        text += " (" + gains.hitPointsDetail + ")";
    }
    text += ", a d" + std::to_string(gains.hitDieSides) + " hit die";
    if (gains.proficiencyBonus) {
        text += ", proficiency bonus +" + std::to_string(*gains.proficiencyBonus);
    }
    if (gains.abilityPoints == 2) {
        text += ", an ability score improvement to choose";
    }
    else if (gains.abilityPoints == 1) {
        text += ", +1 to an ability of your choice";
    }
    for (const ClassFeature& feature : gains.features) {
        text += ", " + feature.name;
    }
    if (!gains.spellSlots.empty()) {
        text += ", " + describeSlotGains(gains.spellSlots);
    }
    return text + ".";
}

std::optional<std::string> improveAbilities(PlayerCharacter& character, Ability first, std::optional<Ability> second,
    const LevellingTable& table, const LevellingSettings& settings, std::string& changes)
{
    if (character.pendingAbilityImprovements.empty()) {
        return "You have no ability score improvement to make.";
    }
    const int points = character.pendingAbilityImprovements.front();
    if (points < 2 && second) {
        return "This improvement raises one ability by 1.";
    }

    AbilityScores improved = character.abilities;
    if (points >= 2 && !second) {
        scoreRef(improved, first) += 2;
    }
    else {
        scoreRef(improved, first) += 1;
        if (second) {
            scoreRef(improved, *second) += 1;
        }
    }
    for (const Ability ability : {first, second.value_or(first)}) {
        if (scoreOf(improved, ability) > settings.abilityScoreMaximum) {
            return std::string{abilityShortName(ability)} + " can't go above "
                + std::to_string(settings.abilityScoreMaximum) + ".";
        }
    }

    for (const Ability ability : {first, second.value_or(first)}) {
        const std::string change = std::string{abilityShortName(ability)} + " "
            + std::to_string(scoreOf(character.abilities, ability)) + " -> " + std::to_string(scoreOf(improved, ability));
        if (changes.find(change) == std::string::npos) {
            changes += (changes.empty() ? "" : ", ") + change;
        }
    }

    // 5e: a higher CON modifier adds HP retroactively, one per level (levels within the table).
    const int constitutionGain = abilityModifier(improved, Ability::Constitution)
        - abilityModifier(character.abilities, Ability::Constitution);
    if (constitutionGain != 0) {
        const int levels = table.empty() ? character.level : std::min(character.level, table.topLevel());
        character.maxHitPoints += constitutionGain * levels;
        character.hitPoints += constitutionGain * levels;
        changes += ", +" + std::to_string(constitutionGain * levels) + " max HP";
    }
    character.abilities = improved;
    character.pendingAbilityImprovements.erase(character.pendingAbilityImprovements.begin());
    return std::nullopt;
}

} // namespace dungeon
