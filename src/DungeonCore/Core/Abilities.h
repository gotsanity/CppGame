#pragma once

namespace dungeon {

// The six 5e ability scores.
struct AbilityScores {
    int strength = 10;
    int dexterity = 10;
    int constitution = 10;
    int intelligence = 10;
    int wisdom = 10;
    int charisma = 10;
};

enum class Ability {
    Strength,
    Dexterity,
    Constitution,
    Intelligence,
    Wisdom,
    Charisma,
};

constexpr int scoreOf(const AbilityScores& scores, Ability ability)
{
    switch (ability) {
    case Ability::Strength: return scores.strength;
    case Ability::Dexterity: return scores.dexterity;
    case Ability::Constitution: return scores.constitution;
    case Ability::Intelligence: return scores.intelligence;
    case Ability::Wisdom: return scores.wisdom;
    case Ability::Charisma: return scores.charisma;
    }
    return 10;
}

// The 5e ability modifier: (score - 10) / 2, rounded down (8-9 -> -1, 10-11 -> 0, 16-17 -> +3).
constexpr int abilityModifier(int score)
{
    const int above = score - 10;
    return above >= 0 ? above / 2 : -((1 - above) / 2);
}

constexpr int abilityModifier(const AbilityScores& scores, Ability ability)
{
    return abilityModifier(scoreOf(scores, ability));
}

} // namespace dungeon
