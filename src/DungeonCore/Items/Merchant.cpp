#include "Items/Merchant.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace dungeon {

std::vector<Item> rollMerchantStock(const MerchantWares& wares, int depth, RandomSource& random)
{
    std::vector<std::size_t> eligible; // indices into wares.wares
    for (std::size_t i = 0; i < wares.wares.size(); ++i) {
        if (wares.wares[i].minDepth <= depth) {
            eligible.push_back(i);
        }
    }
    std::vector<std::size_t> picked;
    if (static_cast<int>(eligible.size()) <= wares.stockSize) {
        picked = eligible;
    }
    else {
        for (int pick = 0; pick < wares.stockSize; ++pick) {
            int total = 0;
            for (const std::size_t index : eligible) {
                total += wares.wares[index].weight;
            }
            int roll = random.uniformInt(1, total);
            for (auto it = eligible.begin(); it != eligible.end(); ++it) {
                roll -= wares.wares[*it].weight;
                if (roll <= 0) {
                    picked.push_back(*it);
                    eligible.erase(it);
                    break;
                }
            }
        }
        std::sort(picked.begin(), picked.end());
    }
    std::vector<Item> stock;
    for (const std::size_t index : picked) {
        stock.push_back(Item{wares.wares[index].item, wares.wares[index].quantity});
    }
    return stock;
}

namespace {

bool isOpenSquare(const Floor& floor, Position square)
{
    if (floor.tileAt(square) != Tile::Floor) {
        return false;
    }
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (!floor.isWalkable({square.x + dx, square.y + dy})) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

std::optional<Position> chooseMerchantSquare(
    const Floor& floor, Position start, Position downStair, RandomSource& random)
{
    const Region* startRegion = floor.regionAt(start);
    const Region* stairRegion = floor.regionAt(downStair);
    std::vector<std::vector<Position>> candidates; // per qualifying region, its open squares
    for (const Region& region : floor.regions()) {
        if (&region == startRegion || &region == stairRegion) {
            continue;
        }
        std::vector<Position> open;
        for (const Position tile : region.tiles) {
            if (tile != start && isOpenSquare(floor, tile)) {
                open.push_back(tile);
            }
        }
        if (!open.empty()) {
            candidates.push_back(std::move(open));
        }
    }
    if (candidates.empty()) {
        return std::nullopt;
    }
    const std::vector<Position>& squares =
        candidates[static_cast<std::size_t>(random.uniformInt(0, static_cast<int>(candidates.size()) - 1))];
    return squares[static_cast<std::size_t>(random.uniformInt(0, static_cast<int>(squares.size()) - 1))];
}

int sellPrice(int value, double sellRatio)
{
    // The epsilon keeps e.g. 10 x 0.3 (2.9999...) at 3.
    return static_cast<int>(std::floor(static_cast<double>(value) * sellRatio + 1e-9));
}

} // namespace dungeon
