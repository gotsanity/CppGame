// Game's targeting orchestration: choosing a creature for an action (a weapon attack now, spells
// later). Which creatures are valid targets, and in what order, is Combat/Targeting.h; this file
// holds the targeting state, the commands that drive it and the log lines.
//
// Melee and targeting: moving into a monster attacks it straight away, and AttackCommand still
// attacks an explicit (or the nearest) target without asking. TargetAttackCommand (the
// executable's F) asks only when there is a choice: one valid target is attacked at once.

#include "Game/Game.h"

#include <algorithm>
#include <span>
#include <string>
#include <vector>

namespace dungeon {

void Game::handle(const TargetAttackCommand& command)
{
    if (paused_) {
        return;
    }
    const bool exploring = mode_ == GameMode::Exploration;
    if (command.hand == Hand::Off) {
        if (!isPlayersTurn()) {
            return;
        }
        if (const std::string problem = offHandAttackProblem(character_, content_.items); !problem.empty()) {
            log_.add(problem);
            return;
        }
        if (!attackedThisTurn_) {
            log_.add("Attack with your main hand first; then your off hand can follow up.");
            return;
        }
        if (!encounter_->budget().hasBonusAction()) {
            log_.add("You have already used your bonus action this turn.");
            return;
        }
    }
    else {
        if (!exploring && !isPlayersTurn()) {
            return;
        }
        if (!exploring && !encounter_->budget().hasAction()) {
            log_.add("You have already used your action this turn.");
            return;
        }
    }
    const PlayerWeaponAttack attack = playerWeaponAttack(character_, content_.items, command.hand, content_.properties);
    if (attack.ammoItem) {
        const std::span<const Item> carried = inventory_.slots();
        const bool hasAmmo = std::any_of(
            carried.begin(), carried.end(), [&](const Item& item) { return item.definition == *attack.ammoItem; });
        if (!hasAmmo) {
            log_.add("You have no " + attack.ammoName + " left for your " + attack.weaponName + ".");
            return;
        }
    }
    heldMove_.reset(); // aiming stops a held walk
    requestTarget(TargetingRequest{"your " + attack.weaponName, attack.reach, 0}, WeaponAttackAction{command.hand},
        "There is nothing in reach to attack.");
}

void Game::requestTarget(const TargetingRequest& request, const TargetAction& action, const std::string& noTargetMessage)
{
    std::vector<int> candidates = validTargetsFor(request);
    if (candidates.empty()) {
        log_.add(noTargetMessage);
        return;
    }
    if (candidates.size() == 1 && request.areaRadius == 0) {
        // Nothing to choose (an area always shows its preview first: it may catch you too).
        Monster& target = *monsterById(candidates.front());
        lastTargetId_ = target.id;
        std::visit([&](const auto& concrete) { resolveTargetAction(concrete, target); }, action);
        return;
    }
    const auto remembered = std::find(candidates.begin(), candidates.end(), lastTargetId_.value_or(0));
    const std::size_t first =
        remembered == candidates.end() ? 0 : static_cast<std::size_t>(remembered - candidates.begin());
    targeting_ = TargetingState{request, action, std::move(candidates), 0};
    log_.add("Aiming " + request.actionName + ".");
    selectTarget(first);
}

std::vector<int> Game::validTargetsFor(const TargetingRequest& request) const
{
    std::vector<TargetCandidate> creatures;
    creatures.reserve(monsters_.size());
    for (const Monster& monster : monsters_) {
        creatures.push_back(TargetCandidate{monster.id, monster.position});
    }
    return validTargets(request, player_, creatures, floor_, revealed_);
}

void Game::selectTarget(std::size_t index)
{
    targeting_->selected = index;
    const Monster& target = *monsterById(targeting_->candidates[index]);
    log_.add("Target: " + definitionOf(target).name + " (" + std::to_string(target.hitPoints) + " HP).");
}

void Game::handle(const NextTargetCommand&)
{
    if (paused_ || !targeting_) {
        return;
    }
    selectTarget((targeting_->selected + 1) % targeting_->candidates.size());
}

void Game::handle(const PreviousTargetCommand&)
{
    if (paused_ || !targeting_) {
        return;
    }
    const std::size_t count = targeting_->candidates.size();
    selectTarget((targeting_->selected + count - 1) % count);
}

void Game::handle(const ConfirmTargetCommand&)
{
    if (paused_ || !targeting_) {
        return;
    }
    const TargetingState state = std::move(*targeting_);
    targeting_.reset();
    Monster* target = monsterById(state.candidates[state.selected]);
    if (target == nullptr) {
        return; // can't happen: nothing moves or dies while the player aims
    }
    lastTargetId_ = target->id;
    std::visit([&](const auto& concrete) { resolveTargetAction(concrete, *target); }, state.action);
}

void Game::handle(const CancelTargetingCommand&)
{
    if (paused_ || !targeting_) {
        return;
    }
    targeting_.reset();
    log_.add("Targeting cancelled.");
}

void Game::resolveTargetAction(const WeaponAttackAction& action, Monster& target)
{
    if (mode_ == GameMode::Exploration) {
        attackFromExploration(target); // the main hand: exploring, there is no off-hand attack
        return;
    }
    playerAttack(target, action.hand);
}

std::optional<TargetingView> Game::targetingView() const
{
    if (!targeting_) {
        return std::nullopt;
    }
    const auto byId = [&](int id) {
        return std::find_if(monsters_.begin(), monsters_.end(), [&](const Monster& monster) { return monster.id == id; });
    };
    TargetingView view;
    view.action = targeting_->request.actionName;
    view.range = targeting_->request.range;
    view.areaRadius = targeting_->request.areaRadius;
    view.candidates = targeting_->candidates;
    view.target = targeting_->candidates[targeting_->selected];
    view.area = areaOfEffect(floor_, byId(view.target)->position, view.areaRadius);
    for (const Position square : view.area) {
        if (square == player_) {
            view.affected.push_back(playerCombatant);
        }
        const auto monster = std::find_if(
            monsters_.begin(), monsters_.end(), [&](const Monster& other) { return other.position == square; });
        if (monster != monsters_.end() && revealed_.isRevealed(square)) {
            view.affected.push_back(monster->id);
        }
    }
    return view;
}

} // namespace dungeon
