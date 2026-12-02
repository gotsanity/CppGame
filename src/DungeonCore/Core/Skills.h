#pragma once

#include "Core/Abilities.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace dungeon {

// The 18 5e skills. A skill check is d20 + the skill's ability modifier, plus the proficiency
// bonus if proficient (twice it with Expertise): see PlayerCharacter::skillModifier. Only Stealth
// is checked anywhere so far (the Rogue's Cunning Action: Hide); the rest exist so class data can
// name them and later checks can use them.
enum class Skill {
    Acrobatics,
    AnimalHandling,
    Arcana,
    Athletics,
    Deception,
    History,
    Insight,
    Intimidation,
    Investigation,
    Medicine,
    Nature,
    Perception,
    Performance,
    Persuasion,
    Religion,
    SleightOfHand,
    Stealth,
    Survival,
};

struct SkillInfo {
    Skill skill;
    std::string_view id;   // as data files name it: "sleight_of_hand"
    std::string_view name; // shown to the player: "Sleight of Hand"
    Ability ability;
};

inline constexpr std::array<SkillInfo, 18> allSkills{{
    {Skill::Acrobatics, "acrobatics", "Acrobatics", Ability::Dexterity},
    {Skill::AnimalHandling, "animal_handling", "Animal Handling", Ability::Wisdom},
    {Skill::Arcana, "arcana", "Arcana", Ability::Intelligence},
    {Skill::Athletics, "athletics", "Athletics", Ability::Strength},
    {Skill::Deception, "deception", "Deception", Ability::Charisma},
    {Skill::History, "history", "History", Ability::Intelligence},
    {Skill::Insight, "insight", "Insight", Ability::Wisdom},
    {Skill::Intimidation, "intimidation", "Intimidation", Ability::Charisma},
    {Skill::Investigation, "investigation", "Investigation", Ability::Intelligence},
    {Skill::Medicine, "medicine", "Medicine", Ability::Wisdom},
    {Skill::Nature, "nature", "Nature", Ability::Intelligence},
    {Skill::Perception, "perception", "Perception", Ability::Wisdom},
    {Skill::Performance, "performance", "Performance", Ability::Charisma},
    {Skill::Persuasion, "persuasion", "Persuasion", Ability::Charisma},
    {Skill::Religion, "religion", "Religion", Ability::Intelligence},
    {Skill::SleightOfHand, "sleight_of_hand", "Sleight of Hand", Ability::Dexterity},
    {Skill::Stealth, "stealth", "Stealth", Ability::Dexterity},
    {Skill::Survival, "survival", "Survival", Ability::Wisdom},
}};

constexpr const SkillInfo& skillInfo(Skill skill)
{
    return allSkills[static_cast<std::size_t>(skill)];
}

// The skill a data file's id names ("stealth"); nullopt for anything else.
constexpr std::optional<Skill> skillFromId(std::string_view id)
{
    for (const SkillInfo& info : allSkills) {
        if (info.id == id) {
            return info.skill;
        }
    }
    return std::nullopt;
}

} // namespace dungeon
