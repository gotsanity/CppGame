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

// The ability score improvement prompt (the exe's own state): U opens it while an improvement is
// pending, then 1-6 pick abilities (STR..CHA). A 2-point improvement takes two picks (the same one
// twice for +2); a 1-point improvement takes one.
struct AbilityPrompt {
    bool open = false;
    int firstPick = -1; // 0-5 once the first of two picks is made
    // Fighter: Y opens the Fighting Style choice while one is waiting; 1-4 pick from
    // dungeon::fightingStyles() (Entities/FightingStyle.h).
    bool styleOpen = false;
};

// The casting menu (the exe's own state): C opens it for a caster; 1-9 cast the spell on that
// line (a spell at a creature then opens targeting); C or another menu closes it. T uses Turn
// Undead (Channel Divinity) directly. A Wizard's spellbook can hold more than 9 spells: 0 shows
// the next page of 9.
struct SpellMenu {
    bool open = false;
    int page = 0;
};

// Spells per casting-menu page (keys 1-9).
inline constexpr int spellMenuPageSize = 9;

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
    const InventoryScreen& inventory = {}, const ShopScreen& shop = {}, const AbilityPrompt& abilityPrompt = {},
    const SpellMenu& spellMenu = {});

} // namespace dungeon::view
