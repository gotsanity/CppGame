#pragma once

// Parsers for the item data files, used by Data/ContentLoader.cpp.

#include "Data/JsonFields.h"
#include "Data/MonsterDefinition.h"
#include "Items/ItemDefinition.h"
#include "Items/LootTable.h"
#include "Items/Merchant.h"

#include <cstddef>
#include <string_view>
#include <vector>

namespace dungeon {

// items.json: { "items": [ { "id", "name", "glyph", "kind", "stackable"?, "value"?,
//                            "effect"?: { "heal"?: "2d4+2" },
//                            "weapon"?: { "damage": "1d8", "properties"?: ["finesse", "light", "heavy",
//                                         "twoHanded", "reach"], "versatile"?: "1d10",
//                                         "ranged"?: { "range": 80, "ammo": "<item id>" } },
//                            "armour"?: { "category": "light|medium|heavy", "baseArmourClass": 11 }
//                                    or { "category": "shield", "armourClassBonus"?: 2 } }, ... ] }
// "weapon" items without a weapon section are improvised (1d4); "armour" items need the
// armour section; "shield" items default to +2.
std::vector<ItemDefinition> parseItems(const JsonFields& fields);

// The index in `items` of the item whose id is the string field `key` (fails naming the field
// when there is none).
std::size_t itemIndex(const JsonFields& fields, std::string_view key, const std::vector<ItemDefinition>& items);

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
