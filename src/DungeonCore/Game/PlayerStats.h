#pragma once

#include <string>
#include <vector>

namespace dungeon {

// One equipment slot and what is in it (empty `item` means the slot is empty).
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
