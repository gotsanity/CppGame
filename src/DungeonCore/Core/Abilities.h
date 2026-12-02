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

// The 5e ability modifier: (score - 10) / 2, rounded down (8-9 -> -1, 10-11 -> 0, 16-17 -> +3).
constexpr int abilityModifier(int score)
{
    const int above = score - 10;
    return above >= 0 ? above / 2 : -((1 - above) / 2);
}

} // namespace dungeon
