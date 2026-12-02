// Game's item orchestration: floor items, pickup, the inventory, using and dropping items, and
// monster drops. The rules (stacking, slots, loot rolls) live in Items/; this file wires them to
// the game state and the log.

#include "Game/Game.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace dungeon {

namespace {

// "the Dagger", or "3 x Potion of Healing" for more than one.
std::string describeItem(const ItemDefinition& definition, int quantity)
{
    return quantity == 1 ? "the " + definition.name : std::to_string(quantity) + " x " + definition.name;
}

} // namespace

std::size_t Game::itemDefinitionFor(std::string_view itemId, int quantity) const
{
    const auto found = std::find_if(content_.items.begin(), content_.items.end(),
        [&](const ItemDefinition& definition) { return definition.id == itemId; });
    if (found == content_.items.end()) {
        throw std::invalid_argument{"unknown item id: " + std::string{itemId}};
    }
    if (quantity < 1 || (quantity > 1 && !found->stackable)) {
        throw std::invalid_argument{"bad quantity " + std::to_string(quantity) + " for item " + found->id};
    }
    return static_cast<std::size_t>(found - content_.items.begin());
}

int Game::placeItem(std::string_view itemId, Position position, int quantity)
{
    const std::size_t definition = itemDefinitionFor(itemId, quantity);
    if (!floor_.isWalkable(position)) {
        throw std::invalid_argument{"an item can only be placed on a walkable square"};
    }
    return addFloorItem(position, Item{definition, quantity});
}

int Game::placeGold(Position position, int amount)
{
    if (amount < 1 || !floor_.isWalkable(position)) {
        throw std::invalid_argument{"gold needs a positive amount and a walkable square"};
    }
    return addFloorItem(position, Item{}, amount);
}

int Game::addFloorItem(Position position, const Item& item, int gold)
{
    FloorItem placed;
    placed.id = nextFloorItemId_++;
    placed.position = position;
    placed.item = item;
    placed.gold = gold;
    floorItems_.push_back(placed);
    return placed.id;
}

bool Game::giveItem(std::string_view itemId, int quantity)
{
    const std::size_t definition = itemDefinitionFor(itemId, quantity);
    return inventory_.add(Item{definition, quantity}, content_.items[definition]);
}

void Game::pickUpHere(bool reportNothing)
{
    bool found = false;
    std::vector<FloorItem> left;
    for (const FloorItem& floorItem : floorItems_) {
        if (floorItem.position != player_) {
            left.push_back(floorItem);
            continue;
        }
        found = true;
        if (floorItem.isGold()) {
            stats_.gold += floorItem.gold;
            log_.add("You pick up " + std::to_string(floorItem.gold) + " gold.");
            continue;
        }
        const ItemDefinition& definition = content_.items[floorItem.item.definition];
        if (!inventory_.add(floorItem.item, definition)) {
            left.push_back(floorItem);
            log_.add("Your pack is full: you leave the " + definition.name + ".");
            continue;
        }
        log_.add("You pick up " + describeItem(definition, floorItem.item.quantity) + ".");
    }
    floorItems_ = std::move(left);
    if (!found && reportNothing) {
        log_.add("There is nothing here to pick up.");
    }
}

void Game::dropLoot(const Monster& monster)
{
    const LootDrop drop = rollLoot(content_.loot.forMonster(definitionOf(monster).id), *random_);
    if (drop.gold > 0) {
        placeGold(monster.position, drop.gold);
    }
    for (const Item& item : drop.items) {
        addFloorItem(monster.position, item);
    }
}

void Game::handle(const PickUpCommand&)
{
    if (paused_ || mode_ == GameMode::Dead) {
        return;
    }
    pickUpHere(true);
}

void Game::handle(const UseItemCommand& command)
{
    if (paused_ || mode_ == GameMode::Dead || (mode_ == GameMode::Combat && !isPlayersTurn())) {
        return;
    }
    if (!inventory_.isValidSlot(command.slot)) {
        log_.add("There is nothing in that slot.");
        return;
    }
    const ItemDefinition& definition = content_.items[inventory_.at(command.slot).definition];
    if (!definition.effect || !definition.effect->heal) {
        log_.add("You can't use the " + definition.name + ".");
        return;
    }
    // 5e: drinking a potion is an action.
    if (mode_ == GameMode::Combat && !encounter_->budget().spendAction()) {
        log_.add("You have already used your action this turn.");
        return;
    }
    inventory_.take(command.slot, 1);
    const DiceExpression& dice = *definition.effect->heal;
    const DiceRoll healing = roll(dice, *random_);
    const int before = character_.hitPoints;
    character_.hitPoints = std::min(character_.maxHitPoints, character_.hitPoints + std::max(0, healing.total));
    log_.add("You drink the " + definition.name + " and regain " + std::to_string(character_.hitPoints - before)
        + " hit points (" + toString(dice) + ": " + describe(healing) + ").");
}

void Game::handle(const DropItemCommand& command)
{
    if (paused_ || mode_ == GameMode::Dead || (mode_ == GameMode::Combat && !isPlayersTurn())) {
        return;
    }
    if (!inventory_.isValidSlot(command.slot)) {
        log_.add("There is nothing in that slot.");
        return;
    }
    const Item dropped = inventory_.take(command.slot, inventory_.at(command.slot).quantity);
    addFloorItem(player_, dropped);
    log_.add("You drop " + describeItem(content_.items[dropped.definition], dropped.quantity) + ".");
}

std::vector<FloorItemView> Game::floorItemViews() const
{
    std::vector<FloorItemView> views;
    for (const FloorItem& floorItem : floorItems_) {
        if (!revealed_.isRevealed(floorItem.position)) {
            continue;
        }
        FloorItemView view;
        view.id = floorItem.id;
        view.position = floorItem.position;
        if (floorItem.isGold()) {
            view.name = "gold";
            view.glyph = '$';
            view.quantity = floorItem.gold;
            view.gold = true;
        }
        else {
            const ItemDefinition& definition = content_.items[floorItem.item.definition];
            view.name = definition.name;
            view.glyph = definition.glyph;
            view.quantity = floorItem.item.quantity;
        }
        views.push_back(std::move(view));
    }
    return views;
}

std::vector<InventorySlotView> Game::inventoryView() const
{
    std::vector<InventorySlotView> views;
    for (const Item& item : inventory_.slots()) {
        const ItemDefinition& definition = content_.items[item.definition];
        views.push_back(InventorySlotView{definition.name, definition.glyph, definition.kind, item.quantity,
            definition.effect.has_value(), defaultSlotFor(definition, character_.equipment).has_value()});
    }
    return views;
}

} // namespace dungeon
