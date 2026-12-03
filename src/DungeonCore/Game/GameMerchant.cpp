// Game's merchant orchestration: placing the merchant on every few floors, opening the shop, and
// buying and selling for gold. The rules (stock rolls, placement, prices) live in Items/Merchant.h.

#include "Game/Game.h"

#include "Core/SeededRandom.h"

#include <stdexcept>
#include <string>

namespace dungeon {

namespace {

// The merchant's placement and stock draw from their own stream, derived from the floor seed, so
// they never shift the run's other random draws.
constexpr std::uint64_t merchantStream = 0x6D65726368616E74ull; // "merchant"

} // namespace

void Game::placeMerchantOnFloor(std::uint64_t floorSeed, Position start, Position downStair)
{
    merchant_.reset(); // the merchant belongs to its floor
    if (depth_ % settings().merchant.everyFloors != 0) {
        return;
    }
    SeededRandom random{floorSeed ^ merchantStream};
    const std::optional<Position> square = chooseMerchantSquare(floor_, start, downStair, random);
    if (!square) {
        return; // no region away from the start and the stair: no shop on this floor
    }
    const Region* region = floor_.regionAt(*square);
    merchant_ = Merchant{*square, region->id, rollMerchantStock(content_.merchant, depth_, random)};
    rollMagicOnto(merchant_->stock, random);
    log_.add("You hear a merchant calling out their wares somewhere on this floor.");
}

void Game::placeMerchant(Position position)
{
    if (floor_.tileAt(position) != Tile::Floor || isOccupied(position)) {
        throw std::invalid_argument{"the merchant can only be placed on a free floor square"};
    }
    SeededRandom random{runSeed_ ^ static_cast<std::uint64_t>(depth_) ^ merchantStream};
    std::optional<int> region;
    if (const Region* found = floor_.regionAt(position)) {
        region = found->id;
    }
    merchant_ = Merchant{position, region, rollMerchantStock(content_.merchant, depth_, random)};
    rollMagicOnto(merchant_->stock, random);
}

std::optional<Position> Game::merchantPosition() const
{
    return merchant_ ? std::optional{merchant_->position} : std::nullopt;
}

bool Game::isMerchantAt(Position position) const
{
    return merchant_ && merchant_->position == position;
}

void Game::openShop()
{
    mode_ = GameMode::Merchant;
    heldMove_.reset();
    log_.add("The merchant greets you: \"Have a look at my wares.\"");
}

bool Game::checkTrading()
{
    if (mode_ == GameMode::Merchant) {
        return true;
    }
    if (mode_ == GameMode::Combat) {
        log_.add("You can't trade in the middle of a fight.");
    }
    else {
        log_.add("There is no one here to trade with.");
    }
    return false;
}

void Game::handle(const BuyCommand& command)
{
    if (paused_ || mode_ == GameMode::Dead || mode_ == GameMode::CharacterCreation || !checkTrading()) {
        return;
    }
    if (command.offer < 0 || command.offer >= static_cast<int>(merchant_->stock.size())) {
        log_.add("The merchant has nothing like that.");
        return;
    }
    Item& offer = merchant_->stock[static_cast<std::size_t>(command.offer)];
    const ItemDefinition& definition = content_.items[offer.definition];
    const std::string name = itemNameOf(offer);
    const int price = itemValueOf(offer);
    if (stats_.gold < price) {
        log_.add("You can't afford the " + name + " (" + std::to_string(price) + " gold).");
        return;
    }
    Item bought = offer; // one of the offer, with its +N and properties
    bought.quantity = 1;
    if (!inventory_.add(bought, definition)) {
        log_.add("Your pack is full: you can't carry the " + name + ".");
        return;
    }
    stats_.gold -= price;
    if (--offer.quantity == 0) {
        merchant_->stock.erase(merchant_->stock.begin() + command.offer);
    }
    log_.add("You buy the " + name + " for " + std::to_string(price) + " gold.");
}

void Game::handle(const SellCommand& command)
{
    if (paused_ || mode_ == GameMode::Dead || mode_ == GameMode::CharacterCreation || !checkTrading()) {
        return;
    }
    if (!inventory_.isValidSlot(command.slot)) {
        log_.add("There is nothing in that slot.");
        return;
    }
    const Item& item = inventory_.at(command.slot);
    const std::string name = itemNameOf(item);
    const int price = sellPrice(itemValueOf(item), settings().merchant.sellRatio);
    if (price < 1) {
        log_.add("The merchant has no use for the " + name + ".");
        return;
    }
    inventory_.take(command.slot, 1);
    stats_.gold += price;
    log_.add("You sell the " + name + " for " + std::to_string(price) + " gold.");
}

void Game::handle(const LeaveMerchantCommand&)
{
    if (mode_ != GameMode::Merchant) {
        return;
    }
    mode_ = GameMode::Exploration;
    log_.add("You leave the merchant.");
}

std::optional<ShopView> Game::shopView() const
{
    if (mode_ != GameMode::Merchant || !merchant_) {
        return std::nullopt;
    }
    ShopView view;
    for (const Item& offer : merchant_->stock) {
        const ItemDefinition& definition = content_.items[offer.definition];
        view.offers.push_back(ShopOfferView{itemNameOf(offer), definition.glyph, definition.kind, offer.quantity,
            itemValueOf(offer), itemDescriptionOf(offer)});
    }
    for (const Item& item : inventory_.slots()) {
        view.sellPrices.push_back(sellPrice(itemValueOf(item), settings().merchant.sellRatio));
    }
    return view;
}

} // namespace dungeon
