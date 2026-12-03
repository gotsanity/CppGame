#pragma once

// Helpers for item and loot facade tests: small items.json / loot.json fixtures, staged games
// that carry them, and looking things up in the snapshot.

#include "Support/CombatTestSupport.h"
#include "Support/StagedGame.h"

#include <stdexcept>
#include <string>
#include <vector>

namespace dungeon::test {

// A healing potion: stackable consumable, heals 2d4+2.
inline std::string healingPotionJson(const std::string& id = "potion", const std::string& dice = "2d4+2")
{
    return R"({ "id": ")" + id + R"(", "name": "Potion of Healing", "glyph": "!", "kind": "consumable",
        "stackable": true, "effect": { "heal": ")" + dice + R"(" } })";
}

// A plain item that does not stack (a weapon without a "weapon" section: improvised, 1d4).
inline std::string plainItemJson(const std::string& id, const std::string& name = "Dagger")
{
    return R"({ "id": ")" + id + R"(", "name": ")" + name + R"j(", "glyph": ")", "kind": "weapon" })j";
}

// items.json holding `definitions` (comma-separated JSON objects).
inline std::string itemsFile(const std::string& definitions)
{
    return R"({ "items": [ )" + definitions + " ] }";
}

// The items every item test uses: "potion" (stackable, heals 2d4+2) and "dagger" (doesn't stack).
inline std::string standardItemsFile()
{
    return itemsFile(healingPotionJson() + ", " + plainItemJson("dagger"));
}

// StagedOptions carrying items.json (and loot.json, if given).
inline StagedOptions withItems(const std::string& itemsJson, const std::string& lootJson = {})
{
    StagedOptions options;
    options.extraFiles.emplace("items.json", itemsJson);
    if (!lootJson.empty()) {
        options.extraFiles.emplace("loot.json", lootJson);
    }
    return options;
}

// Where `marker` first appears on a staged map.
inline Position markerOn(const std::vector<std::string>& rows, char marker)
{
    for (std::size_t y = 0; y < rows.size(); ++y) {
        const auto x = rows[y].find(marker);
        if (x != std::string::npos) {
            return {static_cast<int>(x), static_cast<int>(y)};
        }
    }
    throw std::invalid_argument{std::string{"marker not on the staged map: "} + marker};
}

// The inventory slot holding an item named `name`, or nullptr.
inline const InventorySlotView* slotNamed(const Snapshot& snapshot, const std::string& name)
{
    for (const InventorySlotView& slot : snapshot.inventory) {
        if (slot.name == name) {
            return &slot;
        }
    }
    return nullptr;
}

} // namespace dungeon::test
