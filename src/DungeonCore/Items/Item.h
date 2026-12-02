#pragma once

#include "World/Position.h"

#include <cstddef>

namespace dungeon {

// An item the player can hold: a definition and how many. Non-stackable items always have
// quantity 1. Magic items will carry their rolled bonus and properties here too; items only
// stack when everything but the quantity matches (sameKindAs).
struct Item {
    std::size_t definition = 0; // index into ContentSet::items
    int quantity = 1;

    // Would `other` merge into this stack (given the definition is stackable)?
    bool sameKindAs(const Item& other) const { return definition == other.definition; }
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
