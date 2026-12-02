#pragma once

// Helpers for merchant facade tests: priced items, merchant.json fixtures, gold, and getting the
// player to a given depth on a staged map.

#include "Support/ItemTestSupport.h"
#include "Support/StagedGame.h"

#include <string>
#include <vector>

namespace dungeon::test {

// An item with a price. Consumables heal 1d4 (they need an effect) and stack.
inline std::string pricedItemJson(const std::string& id, const std::string& name, int value,
    const std::string& kind = "weapon")
{
    std::string json = R"({ "id": ")" + id + R"(", "name": ")" + name + R"(", "glyph": "*", "kind": ")" + kind
        + R"(", "value": )" + std::to_string(value);
    if (kind == "consumable") {
        json += R"(, "effect": { "heal": "1d4" })";
    }
    return json + " }";
}

// The items every trade test uses: "potion" (stackable, 50 gold), "dagger" (2 gold),
// "sword" (15 gold) and "rock" (worth nothing).
inline std::string tradeItemsFile()
{
    return itemsFile(pricedItemJson("potion", "Potion of Healing", 50, "consumable") + ", "
        + pricedItemJson("dagger", "Dagger", 2) + ", " + pricedItemJson("sword", "Longsword", 15) + ", "
        + pricedItemJson("rock", "Rock", 0, "misc"));
}

// merchant.json: `stockSize` wares picked from `wares` (comma-separated JSON objects).
inline std::string merchantFile(int stockSize, const std::string& wares)
{
    return R"({ "stockSize": )" + std::to_string(stockSize) + R"(, "wares": [ )" + wares + " ] }";
}

// One ware: `quantity` of `item`, sold from `minDepth` on.
inline std::string wareJson(const std::string& item, int quantity = 1, int minDepth = 1)
{
    return R"({ "item": ")" + item + R"(", "quantity": )" + std::to_string(quantity) + R"(, "minDepth": )"
        + std::to_string(minDepth) + " }";
}

// StagedOptions carrying items.json and merchant.json.
inline StagedOptions withMerchant(const std::string& itemsJson, const std::string& merchantJson,
    StagedLayout layout = StagedLayout::OneRoom)
{
    StagedOptions options = withItems(itemsJson);
    options.extraFiles.emplace("merchant.json", merchantJson);
    options.layout = layout;
    return options;
}

// Gives the player `amount` gold (drops it on their square and picks it up).
inline void giveGold(Game& game, int amount)
{
    game.placeGold(game.snapshot().playerPosition, amount);
    game.submit(PickUpCommand{});
}

// On a staged map whose '>' is directly east of '@': steps onto the stair and descends until
// the player is at `depth`.
inline void descendEastTo(Game& game, int depth)
{
    while (game.snapshot().stats.depth < depth) {
        game.submit(MoveCommand{Direction::East});
        game.submit(StopMovingCommand{});
        game.submit(DescendCommand{});
    }
}

} // namespace dungeon::test
