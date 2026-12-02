#pragma once

#include "Console/ScreenBuffer.h"
#include "Game/Snapshot.h"

#include <string>
#include <vector>

namespace dungeon::view {

// The inventory screen's view state (the exe's own, not the game's): open or not, and which
// slot the cursor is on.
struct InventoryScreen {
    bool open = false;
    int cursor = 0;

    // Keeps the cursor on a slot that exists (after items are used up or dropped).
    void clampTo(int slots) { cursor = slots == 0 ? 0 : (cursor < 0 ? 0 : (cursor >= slots ? slots - 1 : cursor)); }
};

// The shop screen's view state, while trading: which list (buy or sell) and which line.
struct ShopScreen {
    bool selling = false;
    int cursor = 0;

    void clampTo(int lines) { cursor = lines == 0 ? 0 : (cursor < 0 ? 0 : (cursor >= lines ? lines - 1 : cursor)); }
};

// Draws one frame of the game from the facade's snapshot and message log; with the inventory
// screen open, the inventory replaces the map view; while trading, the shop does.
// No game rules here: it only reads what the facade exposes.
void drawGame(console::ScreenBuffer& frame, const Snapshot& snapshot, const std::vector<std::string>& messages,
    const InventoryScreen& inventory = {}, const ShopScreen& shop = {});

} // namespace dungeon::view
