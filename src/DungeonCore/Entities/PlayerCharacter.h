#pragma once

#include "Core/Abilities.h"
#include "Core/Dice.h"
#include "Entities/RacialTrait.h"

#include <string>
#include <vector>

namespace dungeon {

// The weapon the player attacks with. Until equipment exists (gear ticket), the character
// carries exactly one.
struct Weapon {
    std::string name = "Fists";
    DiceExpression damage{1, 4, 0}; // the weapon's own dice; the ability modifier is added on top
    Ability ability = Ability::Strength; // the ability its attack and damage rolls use
};

// The player's combat numbers. Game holds one; character creation (classes, races) and
// equipment replace the placeholder through Game::setPlayerCharacter. Combat code reads attack
// bonus, damage and AC from here, never from literals.
struct PlayerCharacter {
    AbilityScores abilities;
    int proficiencyBonus = 2;
    int maxHitPoints = 10;
    int hitPoints = 10;
    int armourClass = 10;
    int speed = 30; // feet per turn; 5 ft = one square
    Weapon weapon;

    // Who the character is (set by character creation; the placeholder leaves them empty).
    std::string className; // e.g. "Fighter"
    std::string raceName;  // e.g. "Elf"
    int level = 1;
    int hitDie = 10; // sides of the class's hit die (levelling and short rests roll it)
    std::vector<Ability> savingThrowProficiencies;
    RacialTrait trait;
    // What else is worn, by name, for the stats panel (empty: nothing). The items ticket
    // replaces these with real equipment.
    std::string armourName;
    std::string offHandName;
    std::vector<std::string> pack; // other starting gear
};

// A stand-in level-1 fighter until character creation exists: STR 16, DEX 14, CON 14, 12 HP,
// AC 16 (chain mail), a longsword (1d8, STR).
inline PlayerCharacter placeholderCharacter()
{
    PlayerCharacter character;
    character.abilities = AbilityScores{16, 14, 14, 10, 12, 8};
    character.proficiencyBonus = 2;
    character.maxHitPoints = 12;
    character.hitPoints = 12;
    character.armourClass = 16;
    character.speed = 30;
    character.weapon = Weapon{"Longsword", DiceExpression{1, 8, 0}, Ability::Strength};
    return character;
}

} // namespace dungeon
