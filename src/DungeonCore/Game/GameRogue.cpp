// Rogue class features that need the game state: Cunning Action (Dash, Hide) and being hidden.
// Sneak Attack is part of the player's attack (GameCombat.cpp, rules in Combat/SneakAttack.h).

#include "Game/Game.h"

#include "Combat/Hide.h"
#include "World/LineOfSight.h"

#include <string>
#include <vector>

namespace dungeon {

void Game::handle(const CunningActionCommand& command)
{
    if (paused_ || !isPlayersTurn()) {
        return;
    }
    if (!character_.hasFeature("cunning_action")) {
        log_.add("You don't have Cunning Action.");
        return;
    }
    if (!encounter_->budget().spendBonusAction()) {
        log_.add("You have already used your bonus action this turn.");
        return;
    }
    switch (command.action) {
    case CunningAction::Dash: {
        const int squares = playerSpeed(character_, content_.properties) / TurnBudget::feetPerSquare;
        encounter_->budget().addMovement(squares);
        log_.add("Cunning Action: you dash (+" + std::to_string(squares) + " squares of movement).");
        break;
    }
    case CunningAction::Hide: hide(); break;
    }
}

void Game::hide()
{
    std::vector<int> watchers; // the passive Perception of every enemy in the fight that can see you
    for (const Monster& monster : monsters_) {
        if (monster.aware && hasLineOfSight(floor_, monster.position, player_)) {
            watchers.push_back(passivePerception(definitionOf(monster)));
        }
    }
    const HideAttempt attempt = attemptHide(character_.skillModifier(Skill::Stealth), watchers, *random_);
    if (!attempt.roll) {
        log_.add("Cunning Action: you hide where no enemy can see you.");
    }
    else {
        const std::string sign = attempt.modifier < 0 ? " - " : " + ";
        log_.add("Cunning Action: you try to hide (Stealth): " + std::to_string(attempt.roll->natural) + sign
            + std::to_string(attempt.modifier < 0 ? -attempt.modifier : attempt.modifier) + " = "
            + std::to_string(attempt.total) + " vs passive Perception " + std::to_string(attempt.passivePerception)
            + (attempt.hidden ? ", hidden." : ", seen."));
    }
    if (attempt.hidden) {
        hiddenSinceRound_ = encounter_->round();
    }
}

void Game::endHiddenAtEndOfTurn()
{
    // Hidden lasts through the rest of this turn and all of the next one.
    if (hiddenSinceRound_ && encounter_ && encounter_->round() > *hiddenSinceRound_) {
        hiddenSinceRound_.reset();
    }
}

} // namespace dungeon
