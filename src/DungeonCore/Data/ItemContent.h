#pragma once

// Parsers for the item data files, used by Data/ContentLoader.cpp.

#include "Data/JsonFields.h"
#include "Data/MonsterDefinition.h"
#include "Items/ItemDefinition.h"
#include "Items/LootTable.h"
#include "Items/Merchant.h"

#include <vector>

namespace dungeon {

// items.json: { "items": [ { "id", "name", "glyph", "kind", "stackable"?, "value"?,
//                            "effect"?: { "heal"?: "2d4+2" } }, ... ] }
std::vector<ItemDefinition> parseItems(const JsonFields& fields);

// loot.json: { "default"?: <table>, "monsters"?: { "<monster id>": <table>, ... } } where
//   <table> = { "gold"?: "2d6", "itemChancePercent"?: 0-100,
//               "items"?: [ { "item": "<item id>", "weight"?: 1, "quantity"?: 1 }, ... ] }
// Item ids must be in `items`, monster ids in `monsters`.
LootTables parseLoot(
    const JsonFields& fields, const std::vector<ItemDefinition>& items, const std::vector<MonsterDefinition>& monsters);

// merchant.json: { "stockSize": 4,
//                  "wares": [ { "item": "<item id>", "weight"?: 1, "quantity"?: 1, "minDepth"?: 1 }, ... ] }
// Item ids must be in `items`, and every ware must have a value above 0 (its price).
MerchantWares parseMerchantWares(const JsonFields& fields, const std::vector<ItemDefinition>& items);

} // namespace dungeon
