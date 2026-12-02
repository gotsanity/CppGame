#include "Data/ItemContent.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

namespace dungeon {

namespace {

ItemDefinition parseItem(const JsonFields& fields)
{
    ItemDefinition item;
    item.id = fields.requiredString("id");
    item.name = fields.requiredString("name");
    item.glyph = fields.requiredChar("glyph");
    const std::string kind = fields.requiredString("kind");
    const std::optional<ItemKind> parsedKind = itemKindFromName(kind);
    if (!parsedKind) {
        fields.fail("kind", "unknown item kind \"" + kind + "\"");
    }
    item.kind = *parsedKind;
    item.stackable = fields.has("stackable")
        ? fields.requiredBool("stackable")
        : item.kind == ItemKind::Consumable || item.kind == ItemKind::Scroll;
    if (fields.has("value")) {
        item.value = fields.requiredInt("value");
        if (item.value < 0) {
            fields.fail("value", "must not be negative, got " + std::to_string(item.value));
        }
    }
    if (fields.has("effect")) {
        const JsonFields effect = fields.requiredObject("effect");
        ItemEffect parsed;
        if (effect.has("heal")) {
            parsed.heal = effect.requiredDice("heal");
        }
        item.effect = parsed;
    }
    if (item.kind == ItemKind::Consumable && !(item.effect && item.effect->heal)) {
        fields.fail("effect", "a consumable needs an effect (e.g. \"heal\": \"2d4+2\")");
    }
    return item;
}

std::size_t itemIndex(const JsonFields& fields, std::string_view key, const std::vector<ItemDefinition>& items)
{
    const std::string id = fields.requiredString(key);
    const auto found =
        std::find_if(items.begin(), items.end(), [&](const ItemDefinition& item) { return item.id == id; });
    if (found == items.end()) {
        fields.fail(key, "no item \"" + id + "\" in items.json");
    }
    return static_cast<std::size_t>(found - items.begin());
}

LootTable parseLootTable(const JsonFields& fields, const std::vector<ItemDefinition>& items)
{
    LootTable table;
    if (fields.has("gold")) {
        table.gold = fields.requiredDice("gold");
    }
    if (fields.has("itemChancePercent")) {
        table.itemChancePercent = fields.requiredInt("itemChancePercent");
        if (table.itemChancePercent < 0 || table.itemChancePercent > 100) {
            fields.fail("itemChancePercent", "must be between 0 and 100, got " + std::to_string(table.itemChancePercent));
        }
    }
    if (fields.has("items")) {
        for (const JsonFields& entryFields : fields.requiredObjectArray("items")) {
            LootEntry entry;
            entry.item = itemIndex(entryFields, "item", items);
            if (entryFields.has("weight")) {
                entry.weight = entryFields.requiredPositiveInt("weight");
            }
            if (entryFields.has("quantity")) {
                entry.quantity = entryFields.requiredPositiveInt("quantity");
                if (entry.quantity > 1 && !items[entry.item].stackable) {
                    entryFields.fail("quantity", "must be 1 for an item that doesn't stack");
                }
            }
            table.items.push_back(entry);
        }
    }
    return table;
}

} // namespace

std::vector<ItemDefinition> parseItems(const JsonFields& fields)
{
    std::vector<ItemDefinition> items;
    for (const JsonFields& entry : fields.requiredObjectArray("items")) {
        ItemDefinition item = parseItem(entry);
        const bool duplicate = std::any_of(
            items.begin(), items.end(), [&](const ItemDefinition& earlier) { return earlier.id == item.id; });
        if (duplicate) {
            entry.fail("id", "duplicate item id \"" + item.id + "\"");
        }
        items.push_back(std::move(item));
    }
    return items;
}

LootTables parseLoot(
    const JsonFields& fields, const std::vector<ItemDefinition>& items, const std::vector<MonsterDefinition>& monsters)
{
    LootTables tables;
    if (fields.has("default")) {
        tables.fallback = parseLootTable(fields.requiredObject("default"), items);
    }
    if (fields.has("monsters")) {
        const JsonFields byMonster = fields.requiredObject("monsters");
        for (const std::string& monsterId : byMonster.keys()) {
            const bool known = std::any_of(monsters.begin(), monsters.end(),
                [&](const MonsterDefinition& monster) { return monster.id == monsterId; });
            if (!known) {
                byMonster.fail(monsterId, "no monster \"" + monsterId + "\" in monsters.json");
            }
            tables.byMonster.emplace(monsterId, parseLootTable(byMonster.requiredObject(monsterId), items));
        }
    }
    return tables;
}

MerchantWares parseMerchantWares(const JsonFields& fields, const std::vector<ItemDefinition>& items)
{
    MerchantWares merchant;
    merchant.stockSize = fields.requiredInt("stockSize");
    if (merchant.stockSize < 0) {
        fields.fail("stockSize", "must not be negative, got " + std::to_string(merchant.stockSize));
    }
    for (const JsonFields& wareFields : fields.requiredObjectArray("wares")) {
        MerchantWare ware;
        ware.item = itemIndex(wareFields, "item", items);
        if (items[ware.item].value < 1) {
            wareFields.fail("item", "\"" + items[ware.item].id + "\" has no value in items.json, so it has no price");
        }
        if (wareFields.has("weight")) {
            ware.weight = wareFields.requiredPositiveInt("weight");
        }
        if (wareFields.has("quantity")) {
            ware.quantity = wareFields.requiredPositiveInt("quantity");
        }
        if (wareFields.has("minDepth")) {
            ware.minDepth = wareFields.requiredPositiveInt("minDepth");
        }
        merchant.wares.push_back(ware);
    }
    return merchant;
}

} // namespace dungeon
