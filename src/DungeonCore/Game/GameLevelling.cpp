// Game's levelling side: XP, level-ups and ability score improvements. The rules (thresholds,
// what a level gives) are in Entities/Levelling.h; this file wires them to the game and the log.

#include "Game/Game.h"

#include "Entities/Levelling.h"

#include <string>

namespace dungeon {

void Game::gainExperience(int amount)
{
    if (amount <= 0 || mode_ == GameMode::Dead) {
        return;
    }
    character_.experience += amount;
    log_.add("You gain " + std::to_string(amount) + " XP.");

    const LevellingTable& table = content_.levelling;
    if (table.empty()) {
        return;
    }
    const LevellingSettings& rules = settings().levelling;
    while (character_.experience >= experienceForLevel(table, rules, character_.level + 1)) {
        const LevelUpGains gains = gainLevel(character_, table, rules, findClass(character_.classId), *random_);
        log_.add(describeLevelUp(gains));
    }
}

void Game::handle(const ImproveAbilitiesCommand& command)
{
    if (mode_ == GameMode::Dead || mode_ == GameMode::CharacterCreation) {
        return;
    }
    std::string changes;
    const std::optional<std::string> refusal = improveAbilities(
        character_, command.first, command.second, content_.levelling, settings().levelling, changes);
    if (refusal) {
        log_.add(*refusal);
        return;
    }
    refreshArmourClass(); // DEX feeds AC, which is cached on the character
    log_.add("You improve your abilities: " + changes + ".");
}

void Game::fillLevellingStats(PlayerStats& stats) const
{
    stats.xp = character_.experience;
    stats.xpToNextLevel = content_.levelling.empty()
        ? 0
        : experienceForLevel(content_.levelling, settings().levelling, character_.level + 1) - character_.experience;
    stats.hitDice = character_.hitDiceAvailable();
    stats.hitDiceMax = character_.level;
    const std::vector<int>& pending = character_.pendingAbilityImprovements;
    stats.pendingAbilityPoints = pending.empty() ? 0 : pending.front();
    stats.pendingAbilityImprovements = static_cast<int>(pending.size());
    stats.features.clear();
    for (const ClassFeature& feature : character_.features) {
        stats.features.push_back(feature.name);
    }
}

} // namespace dungeon
