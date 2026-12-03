#pragma once

#include "Core/Abilities.h"
#include "Core/RandomSource.h"
#include "Data/ClassDefinition.h"
#include "Data/LevellingTable.h"
#include "Entities/ClassFeature.h"
#include "Entities/PlayerCharacter.h"
#include "Game/Settings.h"
#include "Magic/Spellcasting.h"

#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// The rules for XP and levels. Levels 1..table.topLevel() (20 in 5e) follow levelling.json;
// past that, levels are uncapped and each costs LevellingSettings::pastTable.experiencePerLevel
// more XP.
//
// What a level gives (gainLevel):
//   - within the table: hit points = the hit die's fixed average (sides / 2 + 1) or a roll of it
//     (LevellingSettings::hitPoints), plus the CON modifier, at least 1; the 5e proficiency bonus
//     for the level; an Ability Score Improvement (2 points) at the table's ASI levels; and every
//     class feature the class data lists for that level.
//   - past the table: pastTable.hitPointsPerLevel flat HP, the proficiency bonus stays at the top
//     level's, and every pastTable.abilityIncreaseEveryLevels levels a 1-point improvement.
//   - every level: one more hit die (PlayerCharacter::hitDiceAvailable).
//
// HOOK for class features (Fighter, Rogue, ...): list them in classes.json "features" with the
// level they unlock at; gainLevel grants them and the level-up message names them. Features
// whose numbers scale with level (Sneak Attack dice, spell slots) read PlayerCharacter::level
// when used. Something that must happen at the moment of levelling goes in gainLevel and is
// reported through LevelUpGains.

// Total XP needed to reach `level` (level 1: 0). The table must not be empty.
int experienceForLevel(const LevellingTable& table, const LevellingSettings& settings, int level);

// What one level-up gave, for the log.
struct LevelUpGains {
    int level = 0;            // the level reached
    int hitPoints = 0;        // added to max (and current) HP
    std::string hitPointsDetail; // how: "6 + 2 CON", "rolled 3 - 1 CON"; empty for a flat gain
    int hitDieSides = 0;      // the extra hit die gained
    std::optional<int> proficiencyBonus; // the new bonus, when it went up
    int abilityPoints = 0;    // an improvement to choose: 2 (5e ASI), 1 (past the table) or 0
    std::vector<ClassFeature> features; // class features unlocked at this level
    std::vector<SpellSlotGain> spellSlots; // casters: the slots gained (Magic/Spellcasting.h)
};

// Raises `character` by one level (see above). `characterClass` supplies the features (none if
// null). A rolled hit die draws one uniformInt(1, hitDie) from `random`.
LevelUpGains gainLevel(PlayerCharacter& character, const LevellingTable& table, const LevellingSettings& settings,
    const ClassDefinition* characterClass, RandomSource& random);

// "You reach level 4! +8 max HP (6 + 2 CON), a d10 hit die, an ability score improvement to choose."
std::string describeLevelUp(const LevelUpGains& gains);

// Spends the character's oldest pending ability score improvement (see ImproveAbilitiesCommand).
// On success returns nullopt and appends what changed to `changes` ("STR 16 -> 18"); otherwise
// returns why it was refused and changes nothing. A higher CON modifier raises max and current
// HP by the difference for every level within the table (5e).
std::optional<std::string> improveAbilities(PlayerCharacter& character, Ability first, std::optional<Ability> second,
    const LevellingTable& table, const LevellingSettings& settings, std::string& changes);

// "STR", "DEX", ... "CHA".
const char* abilityShortName(Ability ability);

} // namespace dungeon
