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
std::string describeItem(const std::string& name, int quantity)
{
    return quantity == 1 ? "the " + name : std::to_string(quantity) + " x " + name;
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

Item Game::magicItemFor(std::string_view itemId, const ItemMagic& magic) const
{
    Item item{itemDefinitionFor(itemId, 1), 1};
    item.enhancement = magic.enhancement;
    for (const std::string& id : magic.properties) {
        const auto found = std::find_if(content_.properties.begin(), content_.properties.end(),
            [&](const PropertyDefinition& property) { return property.id == id; });
        if (found == content_.properties.end()) {
            throw std::invalid_argument{"unknown property id: " + id};
        }
        item.properties.push_back(static_cast<std::size_t>(found - content_.properties.begin()));
    }
    std::sort(item.properties.begin(), item.properties.end());
    if (const std::string problem = magicProblem(item, content_.items[item.definition], content_.properties);
        !problem.empty()) {
        throw std::invalid_argument{"invalid magic item " + std::string{itemId} + ": " + problem};
    }
    return item;
}

std::string Game::itemNameOf(const Item& item) const
{
    return itemName(item, content_.items[item.definition], content_.properties);
}

std::string Game::itemDescriptionOf(const Item& item) const
{
    return itemDescription(item, content_.items[item.definition], content_.properties);
}

int Game::itemValueOf(const Item& item) const
{
    return itemValue(item, content_.items[item.definition], content_.properties, content_.loot.magic);
}

void Game::rollMagicOnto(std::vector<Item>& items, RandomSource& random) const
{
    for (Item& item : items) {
        rollMagic(item, content_.items[item.definition], content_.loot.magic, content_.properties, depth_, random);
    }
}

int Game::placeItem(std::string_view itemId, Position position, const ItemMagic& magic)
{
    const Item item = magicItemFor(itemId, magic);
    if (!floor_.isWalkable(position)) {
        throw std::invalid_argument{"an item can only be placed on a walkable square"};
    }
    return addFloorItem(position, item);
}

bool Game::giveItem(std::string_view itemId, const ItemMagic& magic)
{
    const Item item = magicItemFor(itemId, magic);
    return inventory_.add(item, content_.items[item.definition]);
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
        const std::string name = itemNameOf(floorItem.item);
        if (!inventory_.add(floorItem.item, definition)) {
            left.push_back(floorItem);
            log_.add("Your pack is full: you leave the " + name + ".");
            continue;
        }
        log_.add("You pick up " + describeItem(name, floorItem.item.quantity) + ".");
        // No identification: every property shows the moment you pick the item up.
        if (const std::string magic = itemDescriptionOf(floorItem.item); !magic.empty()) {
            log_.add(name + ": " + magic + ".");
        }
    }
    floorItems_ = std::move(left);
    if (!found && reportNothing) {
        log_.add("There is nothing here to pick up.");
    }
}

void Game::dropLoot(const Monster& monster)
{
    dropLootFor(definitionOf(monster).id, monster.position);
}

void Game::dropLootFor(std::string_view monsterId, Position position)
{
    // The table's draws (Items/LootTable.h), then each item's magic (Items/MagicItems.h).
    LootDrop drop = rollLoot(content_.loot.forMonster(monsterId), depth_, *random_);
    rollMagicOnto(drop.items, *random_);
    if (drop.gold > 0) {
        placeGold(position, drop.gold);
    }
    for (const Item& item : drop.items) {
        addFloorItem(position, item);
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
    if (definition.spell) {
        readScroll(command.slot);
        return;
    }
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
    log_.add("You drop " + describeItem(itemNameOf(dropped), dropped.quantity) + ".");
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
            view.name = itemNameOf(floorItem.item);
            view.enhancement = floorItem.item.enhancement;
            for (const std::size_t property : floorItem.item.properties) {
                view.properties.push_back(content_.properties[property].name);
            }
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
        InventorySlotView view{itemNameOf(item), definition.glyph, definition.kind, item.quantity,
            definition.effect.has_value() || definition.spell.has_value(), defaultSlotFor(definition, character_.equipment).has_value()};
        view.description = itemDescriptionOf(item);
        views.push_back(std::move(view));
    }
    return views;
}

} // namespace dungeon
