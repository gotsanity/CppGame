// Game's rest side: when a short rest is allowed, and the long rest on descending. The rules
// (hit dice, recharging resources) are in Entities/Rest.h.

#include "Game/Game.h"

#include "Entities/Rest.h"

#include <algorithm>
#include <string>

namespace dungeon {

std::optional<std::string> Game::shortRestRefusal() const
{
    if (mode_ != GameMode::Exploration
        || std::any_of(monsters_.begin(), monsters_.end(), [](const Monster& monster) { return monster.aware; })) {
        return "You can't rest with enemies about.";
    }
    if (shortRestTaken_) {
        return "You have already rested on this floor.";
    }
    return std::nullopt;
}

void Game::handle(const ShortRestCommand& command)
{
    if (paused_ || mode_ == GameMode::Dead) {
        return;
    }
    if (const std::optional<std::string> refusal = shortRestRefusal()) {
        log_.add(*refusal);
        return;
    }
    shortRestTaken_ = true;
    heldMove_.reset();
    log_.add("You take a short rest.");
    int spent = 0;
    while (character_.hitDiceAvailable() > 0 && (command.hitDice ? spent < *command.hitDice
                                                                    : character_.hitPoints < character_.maxHitPoints)) {
        const HitDieSpend spend = spendHitDie(character_, *random_);
        log_.add(describe(spend, character_.hitDie));
        ++spent;
    }
    finishShortRest(character_);
    arcaneRecovery(); // the Wizard (Game/GameWizard.cpp)
    log_.add("You finish resting at " + std::to_string(character_.hitPoints) + "/"
        + std::to_string(character_.maxHitPoints) + " HP, with " + std::to_string(character_.hitDiceAvailable())
        + (character_.hitDiceAvailable() == 1 ? " hit die" : " hit dice") + " left.");
}

void Game::takeLongRest()
{
    log_.add(describe(longRest(character_)));
}

} // namespace dungeon
