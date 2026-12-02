#include "Entities/CharacterBuilder.h"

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

int startingArmourClass(const StartingGear& gear, int dexterityModifier)
{
    int armourClass = 10 + dexterityModifier;
    if (gear.armour) {
        const int dexterity = gear.armour->maxDexterityBonus
            ? std::min(dexterityModifier, *gear.armour->maxDexterityBonus)
            : dexterityModifier;
        armourClass = gear.armour->baseArmourClass + dexterity;
    }
    if (gear.shield) {
        armourClass += gear.shield->armourClassBonus;
    }
    return armourClass;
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
    character.abilities = applyRacialBonuses(rolled, race);
    character.proficiencyBonus = proficiencyBonusForLevel(startingLevel);
    character.hitDie = characterClass.hitDie;
    character.maxHitPoints =
        std::max(1, characterClass.hitDie + abilityModifier(character.abilities, Ability::Constitution));
    character.hitPoints = character.maxHitPoints;

    const StartingGear& gear = characterClass.startingGear;
    character.armourClass =
        startingArmourClass(gear, abilityModifier(character.abilities, Ability::Dexterity));
    character.weapon = gear.weapon;
    character.armourName = gear.armour ? gear.armour->name : "";
    character.offHandName = gear.shield ? gear.shield->name : "";
    character.pack = gear.items;

    character.speed = race.speed;
    character.trait = race.trait;
    character.savingThrowProficiencies = characterClass.savingThrows;
    return character;
}

} // namespace dungeon
