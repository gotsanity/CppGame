#pragma once

#include "Items/Item.h"
#include "Items/ItemDefinition.h"

#include <span>
#include <vector>

namespace dungeon {

// The player's pack: up to `capacity` slots, no weight limit. A stackable item joins an existing
// stack of the same kind (taking no new slot); anything else takes a slot of its own.
// Slots are numbered from 0 in the order items arrived; removing one closes the gap.
class Inventory {
public:
    static constexpr int capacity = 20;

    // Adds `item` (whose definition is `definition`; a non-stackable item has quantity 1).
    // Returns false, adding nothing, if it needs a new slot and every slot is taken.
    bool add(const Item& item, const ItemDefinition& definition);
    // Takes up to `quantity` from `slot` (the slot goes away when emptied) and returns what was
    // taken. `slot` must be valid.
    Item take(int slot, int quantity);

    bool canAdd(const Item& item, const ItemDefinition& definition) const;
    bool isValidSlot(int slot) const { return slot >= 0 && slot < size(); }
    int size() const { return static_cast<int>(slots_.size()); }
    const Item& at(int slot) const { return slots_.at(static_cast<std::size_t>(slot)); }
    std::span<const Item> slots() const { return slots_; }

private:
    // The slot of the stack `item` would join, or -1 (none, or the item doesn't stack).
    int stackFor(const Item& item, const ItemDefinition& definition) const;

    std::vector<Item> slots_;
};

} // namespace dungeon
