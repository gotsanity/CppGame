#pragma once

#include "World/Position.h"

#include <cstddef>
#include <vector>

namespace dungeon {

// An item the player can hold: a definition and how many. Non-stackable items always have
// quantity 1. Magic items carry their rolled +N and properties here (Items/MagicItems.h); items
// only stack when everything but the quantity matches (sameKindAs).
struct Item {
    // The hard cap on +N (5e: +1/+2/+3), so the d20 stays meaningful.
    static constexpr int maxEnhancement = 3;

    std::size_t definition = 0; // index into ContentSet::items
    int quantity = 1;
    // +N: weapons add it to hit and damage, armour and shields to AC. 0..maxEnhancement.
    int enhancement = 0;
    // Magic properties, as indices into ContentSet::properties, in ascending order (no repeats).
    std::vector<std::size_t> properties;

    bool isMagic() const { return enhancement > 0 || !properties.empty(); }

    // Would `other` merge into this stack (given the definition is stackable)?
    bool sameKindAs(const Item& other) const
    {
        return definition == other.definition && enhancement == other.enhancement && properties == other.properties;
    }
};

// Something lying on the current floor: an item, or a pile of gold. It belongs to that floor.
struct FloorItem {
    int id = 0; // unique within the run
    Position position;
    Item item;    // when gold == 0
    int gold = 0; // > 0: a pile of this many gold pieces instead of an item

    bool isGold() const { return gold > 0; }
};

} // namespace dungeon
