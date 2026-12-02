// Game's Fighter features: choosing a Fighting Style (its effects are applied in
// Combat/PlayerGear.cpp), Second Wind and Action Surge. Extra Attack is part of the Attack action
// (Game::playerAttack, GameCombat.cpp).

#include "Game/Game.h"

#include "Entities/FighterFeatures.h"
#include "Entities/FightingStyle.h"

#include <algorithm>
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

void Game::handle(const SecondWindCommand&)
{
    if (paused_ || mode_ == GameMode::Dead || mode_ == GameMode::CharacterCreation) {
        return;
    }
    const bool fighting = mode_ == GameMode::Combat;
    if (fighting && !isPlayersTurn()) {
        return;
    }
    if (!character_.hasFeature(fighter_feature::secondWind)) {
        log_.add("You don't have Second Wind.");
        return;
    }
    if (character_.resources.usesLeft(fighter_feature::secondWind) == 0) {
        log_.add("You have no Second Wind left. Rest to recover it.");
        return;
    }
    if (character_.hitPoints >= character_.maxHitPoints) {
        log_.add("You are already at full health.");
        return;
    }
    if (fighting && !encounter_->budget().spendBonusAction()) {
        log_.add("You have already used your bonus action this turn.");
        return;
    }
    character_.resources.spend(fighter_feature::secondWind);
    const DiceExpression healing = secondWindHealing(character_);
    const DiceRoll rolled = roll(healing, *random_);
    const int before = character_.hitPoints;
    character_.hitPoints = std::min(character_.maxHitPoints, character_.hitPoints + rolled.total);
    log_.add("Second Wind: you regain " + std::to_string(character_.hitPoints - before) + " HP (" + toString(healing)
        + ": " + describe(rolled) + ").");
}

void Game::handle(const ActionSurgeCommand&)
{
    if (paused_ || mode_ == GameMode::Dead || mode_ == GameMode::CharacterCreation) {
        return;
    }
    if (!character_.hasFeature(fighter_feature::actionSurge)) {
        log_.add("You don't have Action Surge.");
        return;
    }
    if (!isPlayersTurn()) {
        log_.add("Action Surge only works on your turn in a fight.");
        return;
    }
    if (character_.resources.usesLeft(fighter_feature::actionSurge) == 0) {
        log_.add("You have no Action Surge left. Rest to recover it.");
        return;
    }
    if (!encounter_->budget().grantExtraAction()) {
        log_.add("You have already used Action Surge this turn.");
        return;
    }
    character_.resources.spend(fighter_feature::actionSurge);
    log_.add("Action Surge! You take an extra action.");
}

void Game::fillFighterStats(PlayerStats& stats) const
{
    const FightingStyleOption* style = chosenFightingStyle(character_);
    stats.fightingStyle = style ? std::string{style->name} : std::string{};
    stats.choosingFightingStyle = canChooseFightingStyle(character_);
}

} // namespace dungeon
