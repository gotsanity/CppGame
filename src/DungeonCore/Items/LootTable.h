#pragma once

#include "Core/Dice.h"
#include "Core/RandomSource.h"
#include "Items/Item.h"
#include "Items/MagicItems.h"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dungeon {

// One possible item drop: which item, how likely relative to the table's other entries, and
// how many (more than 1 only for stackable items).
struct LootEntry {
    std::size_t item = 0; // index into ContentSet::items
    int weight = 1;
    int quantity = 1;
    int minDepth = 1; // dropped only from this depth on (deeper spell scrolls)
};

// What one monster drops when it dies (loot.json). Gold and at most one item.
struct LootTable {
    std::optional<DiceExpression> gold; // no gold when absent
    int itemChancePercent = 0;          // chance of an item drop at all (0-100)
    std::vector<LootEntry> items;       // which item, by weight
};

// Every drop table: one per monster id, and a fallback for monsters without their own. Which
// item drops comes from these; how magic it is comes from the depth bands in `magic`
// (Items/MagicItems.h), which the merchant's stock rolls on too.
struct LootTables {
    LootTable fallback;
    std::map<std::string, LootTable, std::less<>> byMonster;
    MagicLoot magic; // loot.json "magic" (optional: without it nothing is magic)

    const LootTable& forMonster(std::string_view monsterId) const
    {
        const auto found = byMonster.find(monsterId);
        return found == byMonster.end() ? fallback : found->second;
    }
};

// What a dying monster leaves behind.
struct LootDrop {
    int gold = 0;
    std::vector<Item> items;
};

// Rolls `table` at `depth`; only entries whose minDepth <= depth can drop. Draws in this order
// (so tests can force each roll):
//   1. the gold dice, if the table has gold;
//   2. a d100 (uniformInt(1, 100)) against itemChancePercent, if the table has items for this
//      depth and the chance is between 1 and 99 (0 never drops an item, 100 always does without
//      a roll);
//   3. on a drop, uniformInt(1, total weight of those entries) to pick one (in table order).
LootDrop rollLoot(const LootTable& table, int depth, RandomSource& random);

} // namespace dungeon
