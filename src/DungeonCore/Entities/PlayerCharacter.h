#pragma once

#include "Core/Abilities.h"
#include "Core/Dice.h"
#include "Data/SpellDefinition.h"
#include "Core/Skills.h"
#include "Entities/ClassFeature.h"
#include "Entities/LimitedResource.h"
#include "Entities/RacialTrait.h"
#include "Items/Equipment.h"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dungeon {

// A natural attack: what the player hits with while the main hand is empty.
struct Weapon {
    std::string name = "Fists";
    DiceExpression damage{1, 4, 0}; // the weapon's own dice; the ability modifier is added on top
    Ability ability = Ability::Strength; // the ability its attack and damage rolls use
};

// The player's combat numbers. Game holds one; character creation (classes, races) replaces the
// placeholder through Game::setPlayerCharacter. Combat code gets attack bonus, damage and AC
// through Combat/PlayerGear.h, never from literals.
struct PlayerCharacter {
    AbilityScores abilities;
    int proficiencyBonus = 2;
    int maxHitPoints = 10;
    int hitPoints = 10;
    // Derived: the AC that DEX and worn gear give (Combat/PlayerGear.h: playerArmourClass). Game
    // recomputes it whenever the character or its equipment changes, so don't write it: set
    // unarmouredArmourClass or equip armour instead.
    int armourClass = 10;
    // AC with no body armour, before the DEX modifier (5e: 10).
    int unarmouredArmourClass = 10;
    int speed = 30;     // feet per turn; 5 ft = one square
    bool small = false; // a Small race (Halfling): heavy weapons attack at disadvantage
    // What it attacks with while the main hand is empty.
    Weapon unarmed;
    // Worn and wielded items (Items index ContentSet::items). Weapon, armour and shield stats
    // come from these.
    Equipment equipment;

    // Who the character is (set by character creation; the placeholder leaves them empty).
    std::string className; // e.g. "Fighter"
    std::string raceName;  // e.g. "Elf"
    int level = 1;
    int hitDie = 10; // sides of the class's hit die (levelling and short rests roll it)
    std::vector<Ability> savingThrowProficiencies;
    RacialTrait trait;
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
    // Skills (Core/Skills.h): the proficient ones, and those with Expertise (a subset of them,
    // whose proficiency bonus counts twice). From the class data; Expertise may be chosen at
    // creation (CharacterChoice::expertise).
    std::vector<Skill> skillProficiencies;
    std::vector<Skill> expertise;
    // Limited-use resources (Second Wind, spell slots, ...): features grant and spend them; rests
    // recharge them (Entities/Rest.h).
    ResourcePool resources;
    // Spellcasting (Magic/Spellcasting.h): the class's, copied at creation; empty for non-casters.
    std::optional<ClassSpellcasting> spellcasting;
    // SpellList::Known casters (the Wizard): the spell ids it knows (its spellbook). The Cleric
    // ignores this: it knows its whole class list. Magic/Spellcasting.h castableSpells reads it.
    std::vector<std::string> knownSpells;

    int hitDiceAvailable() const { return std::max(0, level - hitDiceSpent); }
    bool hasFeature(std::string_view id) const
    {
        return std::any_of(features.begin(), features.end(), [&](const ClassFeature& f) { return f.id == id; });
    }
    // A skill check's modifier: the skill's ability modifier, + the proficiency bonus if
    // proficient, twice that with Expertise.
    int skillModifier(Skill skill) const
    {
        const auto has = [skill](const std::vector<Skill>& skills) {
            return std::find(skills.begin(), skills.end(), skill) != skills.end();
        };
        const int proficiency = has(expertise) ? 2 * proficiencyBonus : has(skillProficiencies) ? proficiencyBonus : 0;
        return abilityModifier(abilities, skillInfo(skill).ability) + proficiency;
    }
};

// A stand-in level-1 fighter for games without class data: STR 16, DEX 14, CON 14, 12 HP,
// AC 16, and fists that hit like a longsword (1d8, STR).
inline PlayerCharacter placeholderCharacter()
{
    PlayerCharacter character;
    character.abilities = AbilityScores{16, 14, 14, 10, 12, 8};
    character.proficiencyBonus = 2;
    character.maxHitPoints = 12;
    character.hitPoints = 12;
    character.unarmouredArmourClass = 14; // + DEX 2 = 16
    character.armourClass = 16;
    character.speed = 30;
    character.unarmed = Weapon{"Longsword", DiceExpression{1, 8, 0}, Ability::Strength};
    return character;
}

} // namespace dungeon
