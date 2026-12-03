#pragma once

#include "Core/Abilities.h"
#include "Entities/LimitedResource.h"

#include <string>
#include <vector>

namespace dungeon {

// One equipment slot and what is in it (empty `item` means the slot is empty). PlayerStats lists
// them in EquipmentSlot order (Items/Equipment.h); a ranged weapon shows its ammo left,
// e.g. "Shortbow (20)".
struct EquippedItem {
    std::string slot;
    std::string item;
};

// The player's state shown in the stats panel. Until the character, levelling and gear
// systems exist, Game fills this with placeholder values from placeholderPlayerStats().
struct PlayerStats {
    int hp = 0;
    int maxHp = 0;
    int armourClass = 0;
    int level = 1;
    int xp = 0;
    int depth = 1;
    int gold = 0;
    std::vector<EquippedItem> equipment;
    // Who the character is (empty for the placeholder character).
    std::string className; // e.g. "Fighter"
    std::string raceName;  // e.g. "Elf"
    std::string traitName; // the race's trait, e.g. "Keen Senses"
    AbilityScores abilities; // racial bonuses included
    int proficiencyBonus = 2;
    // Levelling: XP still needed for the next level (0 without levelling data), hit dice left
    // and the most there can be (one per level), and the oldest pending ability score
    // improvement's points (2: +2 to one ability or +1 to two; 1: +1 to one; 0: none pending)
    // with how many improvements are waiting in all.
    int xpToNextLevel = 0;
    int hitDice = 1;
    int hitDiceMax = 1;
    int pendingAbilityPoints = 0;
    int pendingAbilityImprovements = 0;
    std::vector<std::string> features; // class features gained, by name
    // Rests: the limited-use resources (Second Wind, spell slots, ...) with uses left, and
    // whether this floor's short rest is still to be taken.
    std::vector<LimitedResource> resources;
    bool shortRestAvailable = true;
    // Fighter: the chosen Fighting Style's name ("" if none), and whether one is still to choose.
    std::string fightingStyle;
    bool choosingFightingStyle = false;
};

// A level-1 adventurer on floor 1 with every equipment slot empty.
inline PlayerStats placeholderPlayerStats()
{
    PlayerStats stats;
    stats.hp = 10;
    stats.maxHp = 10;
    stats.armourClass = 10;
    for (const char* slot : {"Main hand", "Off hand", "Armour", "Cloak", "Amulet", "Ring", "Ring"}) {
        stats.equipment.push_back({slot, ""});
    }
    return stats;
}

} // namespace dungeon
