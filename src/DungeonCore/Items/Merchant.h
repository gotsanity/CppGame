#pragma once

#include "Core/RandomSource.h"
#include "Items/Item.h"
#include "World/Floor.h"
#include "World/Position.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace dungeon {

// One thing the merchant may sell (merchant.json): which item, how many, how likely relative to
// the other wares, and from which depth on (deeper merchants sell better stock).
struct MerchantWare {
    std::size_t item = 0; // index into ContentSet::items
    int weight = 1;
    int quantity = 1;
    int minDepth = 1;
};

// Everything a merchant may sell, and how many different wares each merchant stocks.
struct MerchantWares {
    int stockSize = 0;
    std::vector<MerchantWare> wares;
};

// The merchant on the current floor: where it stands, the region it keeps shop in (no monsters
// are placed there) and what it has left to sell (one Item per offer, quantity = how many).
struct Merchant {
    Position position;
    std::optional<int> region; // Region::id
    std::vector<Item> stock;
};

// Rolls a merchant's stock for `depth`: up to stockSize different wares, picked by weight without
// replacement from those whose minDepth <= depth, listed in merchant.json order. Draws one
// uniformInt(1, remaining weight) per pick (none when every eligible ware fits).
std::vector<Item> rollMerchantStock(const MerchantWares& wares, int depth, RandomSource& random);

// Where the merchant stands on a freshly generated floor: a square in one of the floor's regions
// (rooms or cave pockets) other than the start's and the down-stair's, whose eight neighbours are
// all walkable (so the merchant never blocks a path). Picks a qualifying region, then a square in
// it, uniformly. nullopt if no region qualifies.
std::optional<Position> chooseMerchantSquare(
    const Floor& floor, Position start, Position downStair, RandomSource& random);

// What the merchant pays for an item worth `value`: value x sellRatio, rounded down.
int sellPrice(int value, double sellRatio);

} // namespace dungeon
