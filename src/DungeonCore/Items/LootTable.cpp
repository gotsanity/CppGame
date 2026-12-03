#include "Items/LootTable.h"

#include <algorithm>
#include <iterator>
#include <numeric>
#include <vector>

namespace dungeon {

LootDrop rollLoot(const LootTable& table, int depth, RandomSource& random)
{
    LootDrop drop;
    if (table.gold) {
        drop.gold = std::max(0, roll(*table.gold, random).total);
    }
    std::vector<LootEntry> eligible;
    std::copy_if(table.items.begin(), table.items.end(), std::back_inserter(eligible),
        [&](const LootEntry& entry) { return entry.minDepth <= depth; });
    if (eligible.empty() || table.itemChancePercent <= 0) {
        return drop;
    }
    if (table.itemChancePercent < 100 && random.uniformInt(1, 100) > table.itemChancePercent) {
        return drop;
    }
    const int totalWeight = std::accumulate(eligible.begin(), eligible.end(), 0,
        [](int sum, const LootEntry& entry) { return sum + entry.weight; });
    int pick = random.uniformInt(1, totalWeight);
    for (const LootEntry& entry : eligible) {
        pick -= entry.weight;
        if (pick <= 0) {
            drop.items.push_back(Item{entry.item, entry.quantity});
            break;
        }
    }
    return drop;
}

} // namespace dungeon
