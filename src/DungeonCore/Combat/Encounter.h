#pragma once

#include "Combat/TurnBudget.h"
#include "Core/RandomSource.h"

#include <cstddef>
#include <vector>

namespace dungeon {

// Combatants are named by id: the player is 0, a monster is its Monster::id (always >= 1).
inline constexpr int playerCombatant = 0;

// One combatant's initiative: a d20 plus its DEX modifier.
struct InitiativeEntry {
    int combatant = playerCombatant;
    int roll = 0;     // the d20 as it came up
    int modifier = 0; // DEX modifier
    int total() const { return roll + modifier; }
};

// Rolls initiative (d20 + DEX modifier) for `combatant`.
InitiativeEntry rollInitiative(int combatant, int dexterityModifier, RandomSource& random);

// One fight: who is in it, in what order they act, whose turn it is and what they have left.
// Order: highest total first; ties go to the higher DEX modifier, then to the player, then to
// the lower monster id. The game (Game) runs the turns; the encounter only keeps the book.
class Encounter {
public:
    // Starts round 1 with the first combatant in order; its budget is `firstBudget`.
    // `entries` must not be empty.
    Encounter(std::vector<InitiativeEntry> entries, TurnBudget firstBudget);

    const std::vector<InitiativeEntry>& order() const { return order_; }
    int active() const { return order_[current_].combatant; }
    int round() const { return round_; }
    bool contains(int combatant) const;

    TurnBudget& budget() { return budget_; }
    const TurnBudget& budget() const { return budget_; }

    // Ends the active combatant's turn and starts the next one's, with `budget`; after the last
    // in order, a new round starts from the top. Call nextCombatant() first to size the budget.
    void endTurn(TurnBudget budget);
    // Who acts after the active combatant.
    int nextCombatant() const;

    // A combatant joining mid-fight takes its place in order; the active combatant keeps its turn.
    void join(InitiativeEntry entry);
    // A combatant leaving (a dead monster). It must not be the active combatant.
    void leave(int combatant);

private:
    std::vector<InitiativeEntry> order_;
    std::size_t current_ = 0;
    int round_ = 1;
    TurnBudget budget_;
};

} // namespace dungeon
