#pragma once

#include "Core/Abilities.h"
#include "Core/Dice.h"
#include "Entities/ClassFeature.h"
#include "Entities/LimitedResource.h"
#include "Entities/RacialTrait.h"

#include <algorithm>
#include <string>
#include <string_view>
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

    // Levelling (Entities/Levelling.h).
    std::string classId; // the ClassDefinition id ("fighter"); empty for the placeholder
    int experience = 0;  // total XP earned
    // Hit dice: one per level (d`hitDie`); short rests spend them, long rests recover them.
    int hitDiceSpent = 0;
    // Ability score improvements earned but not yet chosen, oldest first: each is how many points
    // it gives (2 for a 5e ASI: +2 to one ability or +1 to two; 1 past the table: +1 to one).
    std::vector<int> pendingAbilityImprovements;
    // Class features gained so far, in the order gained.
    std::vector<ClassFeature> features;
    // Limited-use resources (Second Wind, spell slots, ...): features grant and spend them; rests
    // recharge them (Entities/Rest.h).
    ResourcePool resources;

    int hitDiceAvailable() const { return std::max(0, level - hitDiceSpent); }
    bool hasFeature(std::string_view id) const
    {
        return std::any_of(features.begin(), features.end(), [&](const ClassFeature& f) { return f.id == id; });
    }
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
