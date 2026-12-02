#pragma once

#include "Core/Abilities.h"
#include "Core/DamageType.h"
#include "Core/Dice.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// The highest spell level the game has (v1 ships spells of levels 0-3; slots go up to 9th).
constexpr int maxSpellLevel = 9;

// How a spell decides whether it works on a creature (5e).
enum class SpellResolution {
    AttackRoll,   // d20 + spell attack bonus against the target's AC
    SavingThrow,  // the target rolls a save against the caster's spell save DC
    Automatic,    // it just happens (Magic Missile's darts, healing)
};

// Who a spell is cast at.
enum class SpellTarget {
    Creature, // a monster picked with targeting (Combat/Targeting.h)
    Self,     // the caster (healing): no targeting
};

// What it costs in combat (5e casting time). Out of combat casting is free of the action economy.
enum class CastingTime {
    Action,
    BonusAction,
};

// One spell from spells.json.
struct SpellDefinition {
    std::string id;   // unique key, e.g. "fireball"
    std::string name; // "Fireball"
    int level = 0;    // 0 = cantrip (unlimited); 1..3 spend a slot of that level or higher
    std::vector<std::string> classes; // class ids whose list it is on ("cleric", "wizard")
    CastingTime castingTime = CastingTime::Action;
    SpellTarget target = SpellTarget::Creature;
    int range = 1; // squares (spells.json gives feet; 5 ft = one square)
    // 0: the target alone. 1: the target and every creature in the 8 squares around it, the
    // caster included (spec: every area spell is a 3x3 square). Area spells use saving throws.
    int areaRadius = 0;
    SpellResolution resolution = SpellResolution::Automatic;
    // SavingThrow only: the ability the target saves with, and whether a success halves the
    // damage (Fireball) or negates it (Sacred Flame).
    Ability saveAbility = Ability::Dexterity;
    bool halfOnSave = false;
    // The damage (or, for healing spells, the hit points restored).
    bool healing = false;
    DiceExpression dice{1, 6, 0};
    std::optional<DamageType> damageType; // untyped when absent
    // Adds the caster's spellcasting ability modifier to the roll (Cure Wounds, Spiritual Weapon).
    bool addAbilityModifier = false;
    // Automatic damage spells: how many separate rolls of `dice` hit the target (Magic Missile: 3).
    int darts = 1;
    // Cantrips: the 5e scaling, one more multiple of the dice at caster levels 5, 11 and 17.
    bool scalesWithLevel = false;
    std::string description; // one line for the casting menu
};

// Which spells a caster can cast.
enum class SpellList {
    WholeClassList, // the Cleric: every spell on its class list up to its highest slot level
    Known,          // the Wizard: only the spells in PlayerCharacter::knownSpells (its spellbook)
};

// Slots of each level (index 0 = 1st level) a caster has at one class level.
using SpellSlots = std::array<int, maxSpellLevel>;

// A class's spellcasting (classes.json "spellcasting"):
//   "spellcasting": { "ability": "wis", "slots": "full", "spellList": "class" | "known" }
// "slots" names a table in spells.json "slotTables"; the loader copies the rows in here.
struct ClassSpellcasting {
    Ability ability = Ability::Wisdom;
    SpellList spellList = SpellList::WholeClassList;
    // Row i: the slots at class level i + 1 (the 5e table goes to level 20; past it see
    // LevellingSettings::PastTable::extraSpellSlotEveryLevels).
    std::vector<SpellSlots> slotTable;
    // SpellList::Known casters: the spell ids a new character's spellbook starts with
    // (classes.json "startingSpells"; every id must be in spells.json).
    std::vector<std::string> startingSpells;
};

} // namespace dungeon
