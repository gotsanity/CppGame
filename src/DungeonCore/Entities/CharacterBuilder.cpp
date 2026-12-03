#include "Entities/CharacterBuilder.h"

#include "Magic/Spellcasting.h"
#include "Entities/FighterFeatures.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <numeric>

namespace dungeon {

AbilityRoll rollAbilityScore(RandomSource& random)
{
    AbilityRoll result;
    for (int& die : result.dice) {
        die = random.uniformInt(1, 6);
    }
    const auto lowest = std::min_element(result.dice.begin(), result.dice.end());
    result.dropped = static_cast<int>(std::distance(result.dice.begin(), lowest));
    result.total = std::accumulate(result.dice.begin(), result.dice.end(), 0) - *lowest;
    return result;
}

AbilityScores applyRacialBonuses(const AbilityScores& rolled, const RaceDefinition& race)
{
    const AbilityScores& bonus = race.abilityBonuses;
    return AbilityScores{
        rolled.strength + bonus.strength,
        rolled.dexterity + bonus.dexterity,
        rolled.constitution + bonus.constitution,
        rolled.intelligence + bonus.intelligence,
        rolled.wisdom + bonus.wisdom,
        rolled.charisma + bonus.charisma,
    };
}

PlayerCharacter buildCharacter(const AbilityScores& rolled, const ClassDefinition& characterClass,
    const RaceDefinition& race)
{
    constexpr int startingLevel = 1;

    PlayerCharacter character;
    character.className = characterClass.name;
    character.classId = characterClass.id;
    for (const ClassFeature& feature : characterClass.features) {
        if (feature.level <= startingLevel) {
            character.features.push_back(feature);
        }
    }
    character.raceName = race.name;
    character.level = startingLevel;
    grantFighterResources(character);
    character.abilities = applyRacialBonuses(rolled, race);
    character.proficiencyBonus = proficiencyBonusForLevel(startingLevel);
    character.hitDie = characterClass.hitDie;
    character.maxHitPoints =
        std::max(1, characterClass.hitDie + abilityModifier(character.abilities, Ability::Constitution));
    character.hitPoints = character.maxHitPoints;

    // Unarmoured until the class's starting gear is put on (Game does that, from items.json).
    character.armourClass = character.unarmouredArmourClass + abilityModifier(character.abilities, Ability::Dexterity);

    character.speed = race.speed;
    character.small = race.small;
    character.trait = race.trait;
    character.savingThrowProficiencies = characterClass.savingThrows;
    character.spellcasting = characterClass.spellcasting;
    if (characterClass.spellcasting) {
        character.knownSpells = characterClass.spellcasting->startingSpells; // the Wizard's spellbook
    }
    updateClassResources(character, 0); // level 1: spell slots, Channel Divinity (Magic/Spellcasting.h)
    character.skillProficiencies = characterClass.skillProficiencies;
    character.expertise = characterClass.expertise;
    return character;
}

} // namespace dungeon
