#pragma once

// Parsers for the item data files, used by Data/ContentLoader.cpp.

#include "Data/JsonFields.h"
#include "Data/MonsterDefinition.h"
#include "Data/SpellDefinition.h"
#include "Items/ItemDefinition.h"
#include "Items/LootTable.h"
#include "Items/MagicProperty.h"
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
//                            "spell"?: "<spell id>" }, ... ]       (scrolls only; the id must be in `spells`)
// "weapon" items without a weapon section are improvised (1d4); "armour" items need the
// armour section; "shield" items default to +2.
std::vector<ItemDefinition> parseItems(const JsonFields& fields, const std::vector<SpellDefinition>& spells);

// The index in `items` of the item whose id is the string field `key` (fails naming the field
// when there is none).
std::size_t itemIndex(const JsonFields& fields, std::string_view key, const std::vector<ItemDefinition>& items);

// loot.json: { "default"?: <table>, "monsters"?: { "<monster id>": <table>, ... } } where
//   <table> = { "gold"?: "2d6", "itemChancePercent"?: 0-100,
//               "items"?: [ { "item": "<item id>", "weight"?: 1, "quantity"?: 1, "minDepth"?: 1 }, ... ] }
// Item ids must be in `items`, monster ids in `monsters`.
// Optional "magic": { "valuePerEnhancement"?: 0, "bands": [ { "minDepth": 1, "chancePercent": 0-100,
//   "enhancementWeights"?: [w+0, w+1, w+2, w+3], "propertyCountWeights"?: [w0, w1, ...] }, ... ] }
// (Items/MagicItems.h). At most four enhancement weights: +3 is the cap.
LootTables parseLoot(
    const JsonFields& fields, const std::vector<ItemDefinition>& items, const std::vector<MonsterDefinition>& monsters);

// properties.json: { "properties": [ { "id", "name", "kinds": ["weapon", "armour", "shield", "cloak",
//                                       "amulet", "ring"], "minDepth"?: 1, "weight"?: 1, "value"?: 0,
//                                       "effect": { "onHitDamage"?: { "dice": "1d6", "type": "fire" },
//                                                   "lifeStealPercent"?: 50, "speedBonus"?: 10,
//                                                   "armourClassBonus"?: 1, "resistances"?: ["fire"] } }, ... ] }
// The effect needs at least one field; onHitDamage and lifeStealPercent only work on weapons.
std::vector<PropertyDefinition> parseProperties(const JsonFields& fields);

// merchant.json: { "stockSize": 4,
//                  "wares": [ { "item": "<item id>", "weight"?: 1, "quantity"?: 1, "minDepth"?: 1 }, ... ] }
// Item ids must be in `items`, and every ware must have a value above 0 (its price).
MerchantWares parseMerchantWares(const JsonFields& fields, const std::vector<ItemDefinition>& items);

} // namespace dungeon
