#include "Items/Inventory.h"

#include <algorithm>
#include <cassert>
#include <iterator>

namespace dungeon {

int Inventory::stackFor(const Item& item, const ItemDefinition& definition) const
{
    if (!definition.stackable) {
        return -1;
    }
    const auto found =
        std::find_if(slots_.begin(), slots_.end(), [&](const Item& held) { return held.sameKindAs(item); });
    return found == slots_.end() ? -1 : static_cast<int>(found - slots_.begin());
}

bool Inventory::canAdd(const Item& item, const ItemDefinition& definition) const
{
    return stackFor(item, definition) >= 0 || size() < capacity;
}

bool Inventory::add(const Item& item, const ItemDefinition& definition)
{
    assert(item.quantity > 0);
    assert(definition.stackable || item.quantity == 1);
    if (const int stack = stackFor(item, definition); stack >= 0) {
        slots_[static_cast<std::size_t>(stack)].quantity += item.quantity;
        return true;
    }
    if (size() >= capacity) {
        return false;
    }
    slots_.push_back(item);
    return true;
}

Item Inventory::take(int slot, int quantity)
{
    assert(isValidSlot(slot) && quantity > 0);
    Item& held = slots_[static_cast<std::size_t>(slot)];
    Item taken = held;
    taken.quantity = std::min(quantity, held.quantity);
    held.quantity -= taken.quantity;
    if (held.quantity == 0) {
        slots_.erase(std::next(slots_.begin(), slot));
    }
    return taken;
}

} // namespace dungeon
