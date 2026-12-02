#include "Combat/Encounter.h"

#include "Core/Dice.h"

#include <algorithm>
#include <cassert>
#include <utility>

namespace dungeon {

namespace {

// True if `a` acts before `b`.
bool actsBefore(const InitiativeEntry& a, const InitiativeEntry& b)
{
    if (a.total() != b.total()) {
        return a.total() > b.total();
    }
    if (a.modifier != b.modifier) {
        return a.modifier > b.modifier;
    }
    return a.combatant < b.combatant; // the player (0) first, then the lower monster id
}

} // namespace

InitiativeEntry rollInitiative(int combatant, int dexterityModifier, RandomSource& random)
{
    return InitiativeEntry{combatant, rollD20(random), dexterityModifier};
}

Encounter::Encounter(std::vector<InitiativeEntry> entries, TurnBudget firstBudget)
    : order_{std::move(entries)}
    , budget_{firstBudget}
{
    assert(!order_.empty());
    std::stable_sort(order_.begin(), order_.end(), actsBefore);
}

bool Encounter::contains(int combatant) const
{
    return std::any_of(order_.begin(), order_.end(),
        [&](const InitiativeEntry& entry) { return entry.combatant == combatant; });
}

int Encounter::nextCombatant() const
{
    return order_[(current_ + 1) % order_.size()].combatant;
}

void Encounter::endTurn(TurnBudget budget)
{
    ++current_;
    if (current_ == order_.size()) {
        current_ = 0;
        ++round_;
    }
    budget_ = budget;
}

void Encounter::join(InitiativeEntry entry)
{
    const int active = this->active();
    const auto place = std::upper_bound(order_.begin(), order_.end(), entry, actsBefore);
    order_.insert(place, entry);
    const auto found = std::find_if(order_.begin(), order_.end(),
        [&](const InitiativeEntry& existing) { return existing.combatant == active; });
    current_ = static_cast<std::size_t>(found - order_.begin());
}

void Encounter::leave(int combatant)
{
    assert(combatant != active());
    const auto found = std::find_if(order_.begin(), order_.end(),
        [&](const InitiativeEntry& entry) { return entry.combatant == combatant; });
    if (found == order_.end()) {
        return;
    }
    if (static_cast<std::size_t>(found - order_.begin()) < current_) {
        --current_;
    }
    order_.erase(found);
}

} // namespace dungeon
