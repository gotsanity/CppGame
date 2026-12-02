// Game's Fighter features: choosing a Fighting Style (its effects are applied in
// Combat/PlayerGear.cpp), Second Wind and Action Surge. Extra Attack is part of the Attack action
// (Game::playerAttack, GameCombat.cpp).

#include "Game/Game.h"

#include "Entities/FightingStyle.h"

#include <string>

namespace dungeon {

void Game::handle(const ChooseFightingStyleCommand& command)
{
    if (mode_ == GameMode::Dead || mode_ == GameMode::CharacterCreation) {
        return;
    }
    if (const std::optional<std::string> refusal = chooseFightingStyle(character_, command.styleId)) {
        log_.add(*refusal);
        return;
    }
    refreshArmourClass(); // Defense changes AC, which is cached on the character
    log_.add("You adopt the " + std::string{chosenFightingStyle(character_)->name} + " fighting style.");
}

void Game::fillFighterStats(PlayerStats& stats) const
{
    const FightingStyleOption* style = chosenFightingStyle(character_);
    stats.fightingStyle = style ? std::string{style->name} : std::string{};
    stats.choosingFightingStyle = canChooseFightingStyle(character_);
}

} // namespace dungeon
