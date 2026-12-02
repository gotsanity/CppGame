#pragma once

namespace dungeon {

// What a creature has left to spend on its turn (5e action economy): movement up to its speed,
// one action and one bonus action. There are no reactions. Every spend returns false, and
// spends nothing, when the budget can't cover it.
class TurnBudget {
public:
    // Movement in squares: speed in feet / 5 (30 ft = 6 squares). A diagonal step is one square.
    static TurnBudget forSpeed(int speedFeet)
    {
        TurnBudget budget;
        budget.movement_ = speedFeet / feetPerSquare;
        budget.action_ = true;
        budget.bonusAction_ = true;
        return budget;
    }

    int movementLeft() const { return movement_; }
    bool hasAction() const { return action_; }
    bool hasBonusAction() const { return bonusAction_; }

    bool spendMovement(int squares = 1)
    {
        if (squares > movement_) {
            return false;
        }
        movement_ -= squares;
        return true;
    }
    // More movement this turn (Dash).
    void addMovement(int squares) { movement_ += squares; }
    bool spendAction() { return spend(action_); }
    bool spendBonusAction() { return spend(bonusAction_); }

    static constexpr int feetPerSquare = 5;

private:
    static bool spend(bool& available)
    {
        const bool had = available;
        available = false;
        return had;
    }

    int movement_ = 0;
    bool action_ = false;
    bool bonusAction_ = false;
};

} // namespace dungeon
