#include "View/GameView.h"

#include "Display/ScreenLayout.h"
#include "Display/Viewport.h"
#include "Entities/FightingStyle.h"
#include "Items/Inventory.h"

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

namespace dungeon::view {

namespace {

wchar_t glyphFor(Tile tile)
{
    switch (tile) {
    case Tile::Wall: return L'#';
    case Tile::Floor: return L'.';
    case Tile::DownStair: return L'>';
    }
    return L'?';
}

// Writes `line` into `area` at row `row`, cut off at the area's right edge.
void textIn(console::ScreenBuffer& frame, const ScreenRect& area, int row, std::string_view line, WORD attributes)
{
    const auto room = static_cast<std::size_t>(area.width - 1);
    frame.text(area.left + 1, area.top + row, line.substr(0, room), attributes);
}

void drawDividers(console::ScreenBuffer& frame)
{
    const int dividerColumn = layout::map.right();
    const int dividerRow = layout::messageLog.top - 1;
    for (int y = 0; y < dividerRow; ++y) {
        frame.put(dividerColumn, y, L'|', console::colour::darkGrey);
    }
    for (int x = 0; x < layout::screen.width; ++x) {
        frame.put(x, dividerRow, x == dividerColumn ? L'+' : L'-', console::colour::darkGrey);
    }
}

// Is `square` in the area preview of the targeting in progress?
bool inArea(const Snapshot& snapshot, Position square)
{
    return snapshot.targeting
        && std::find(snapshot.targeting->area.begin(), snapshot.targeting->area.end(), square)
        != snapshot.targeting->area.end();
}

void drawMap(console::ScreenBuffer& frame, const Snapshot& snapshot)
{
    const ScreenRect& area = layout::map;
    const Floor& floor = snapshot.floor;
    const Viewport view =
        Viewport::centredOn(snapshot.playerPosition, floor.width(), floor.height(), area.width, area.height);

    for (int row = 0; row < area.height; ++row) {
        for (int column = 0; column < area.width; ++column) {
            const Position square = view.toFloor({column, row});
            if (!snapshot.revealed.isRevealed(square)) {
                continue; // hidden (or padding around a floor smaller than the view): left blank
            }
            const Tile tile = floor.tileAt(square);
            const WORD attributes = tile == Tile::Wall ? console::colour::grey : console::colour::darkGrey;
            frame.put(area.left + column, area.top + row, glyphFor(tile),
                inArea(snapshot, square) ? console::colour::areaPreview : attributes);
        }
    }
    for (const FloorItemView& item : snapshot.items) { // under the monsters
        const Position square = view.toScreen(item.position);
        if (square.x >= 0 && square.y >= 0 && square.x < area.width && square.y < area.height) {
            frame.put(area.left + square.x, area.top + square.y, static_cast<wchar_t>(item.glyph),
                item.gold ? console::colour::yellow : console::colour::cyan);
        }
    }
    for (const MonsterView& monster : snapshot.monsters) {
        const Position square = view.toScreen(monster.position);
        if (square.x >= 0 && square.y >= 0 && square.x < area.width && square.y < area.height) {
            WORD attributes = console::colour::red;
            if (snapshot.targeting && snapshot.targeting->target == monster.id) {
                attributes = console::colour::target;
            }
            else if (inArea(snapshot, monster.position)) {
                attributes = console::colour::areaPreview;
            }
            frame.put(area.left + square.x, area.top + square.y, static_cast<wchar_t>(monster.glyph), attributes);
        }
    }
    if (snapshot.merchant) {
        const Position square = view.toScreen(*snapshot.merchant);
        if (square.x >= 0 && square.y >= 0 && square.x < area.width && square.y < area.height) {
            frame.put(area.left + square.x, area.top + square.y, L'M', console::colour::cyan);
        }
    }
    const Position player = view.toScreen(snapshot.playerPosition);
    frame.put(area.left + player.x, area.top + player.y, L'@',
        inArea(snapshot, snapshot.playerPosition) ? console::colour::areaPreview : console::colour::yellow);
}

// The inventory screen, in place of the map view: one line per slot, the cursor's highlighted.
void drawInventory(console::ScreenBuffer& frame, const Snapshot& snapshot, const InventoryScreen& screen)
{
    const ScreenRect& area = layout::map;
    textIn(frame, area, 1, "Inventory (" + std::to_string(snapshot.inventory.size()) + " / " + std::to_string(Inventory::capacity) + ")", console::colour::white);
    if (snapshot.inventory.empty()) {
        textIn(frame, area, 3, "Your pack is empty.", console::colour::darkGrey);
    }
    for (std::size_t i = 0; i < snapshot.inventory.size(); ++i) {
        const InventorySlotView& slot = snapshot.inventory[i];
        std::string line = std::string(1, static_cast<char>('a' + i)) + ") " + std::string(1, slot.glyph) + " " + slot.name;
        if (slot.quantity > 1) {
            line += " x" + std::to_string(slot.quantity);
        }
        const bool selected = static_cast<int>(i) == screen.cursor;
        textIn(frame, area, 3 + static_cast<int>(i), line, selected ? console::colour::highlight : console::colour::white);
    }
    // What is worn, numbered for the unequip keys (the stats panel lists the same).
    const int equippedTop = 3 + Inventory::capacity + 1;
    for (std::size_t i = 0; i < snapshot.stats.equipment.size(); ++i) {
        const EquippedItem& item = snapshot.stats.equipment[i];
        const std::string line = std::to_string(i + 1) + ") " + item.slot + ": " + (item.item.empty() ? "-" : item.item);
        frame.text(area.left + 1 + static_cast<int>(i % 4) * 22, area.top + equippedTop + static_cast<int>(i / 4),
            line.substr(0, 21), console::colour::grey);
    }
    // The selected item's magic, in full (no identification: it is all known).
    if (screen.cursor >= 0 && screen.cursor < static_cast<int>(snapshot.inventory.size())) {
        const std::string& description = snapshot.inventory[static_cast<std::size_t>(screen.cursor)].description;
        if (!description.empty()) {
            textIn(frame, area, area.height - 3, description, console::colour::cyan);
        }
    }
    textIn(frame, area, area.height - 1,
        "W/S: select  E: use/equip  R: equip off hand  X: drop  1-7: unequip  I/Esc: close", console::colour::darkGrey);
}

// The casting menu, in place of the map view: the spells castable now (a Wizard's spellbook),
// one page of 9 at a time, numbered for 1-9.
void drawSpellMenu(console::ScreenBuffer& frame, const Snapshot& snapshot, const SpellMenu& menu)
{
    const ScreenRect& area = layout::map;
    const SpellcastingView& magic = *snapshot.spellcasting;
    const int count = static_cast<int>(magic.spells.size());
    const int pages = std::max(1, (count + spellMenuPageSize - 1) / spellMenuPageSize);
    const int page = menu.page % pages;
    textIn(frame, area, 1,
        std::string{magic.spellbook ? "Spellbook" : "Spells"} + " (" + magic.ability + ": save DC "
            + std::to_string(magic.saveDc) + ", spell attack +" + std::to_string(magic.attackBonus) + ")"
            + (pages > 1 ? "  page " + std::to_string(page + 1) + "/" + std::to_string(pages) : std::string{}),
        console::colour::white);
    if (magic.spells.empty()) {
        textIn(frame, area, 3, "You know no spells you can cast.", console::colour::darkGrey);
    }
    for (int i = 0; i < spellMenuPageSize && page * spellMenuPageSize + i < count; ++i) {
        const SpellView& spell = magic.spells[static_cast<std::size_t>(page * spellMenuPageSize + i)];
        std::string line = std::to_string(i + 1) + ") " + spell.name + "  ["
            + (spell.level == 0 ? std::string{"cantrip"} : "level " + std::to_string(spell.level)) + "]";
        if (spell.bonusAction) {
            line += " bonus action";
        }
        if (spell.area) {
            line += " 3x3 area";
        }
        if (!spell.description.empty()) {
            line += "  " + spell.description;
        }
        textIn(frame, area, 3 + i, line, spell.slotAvailable ? console::colour::white : console::colour::darkGrey);
    }
    if (magic.spellbook) {
        textIn(frame, area, 4 + spellMenuPageSize, "Use a spell scroll (I, then E) to copy it into your spellbook.",
            console::colour::darkGrey);
    }
    textIn(frame, area, area.height - 1,
        std::string{"1-9: cast  C: close"} + (pages > 1 ? "  0: next page" : "")
            + (magic.turnUndead ? "  T: Turn Undead" : ""),
        console::colour::darkGrey);
}

// The merchant's shop, in place of the map view: the buy list (the merchant's stock) or the sell
// list (your pack, at what the merchant pays), the cursor's line highlighted.
void drawShop(console::ScreenBuffer& frame, const Snapshot& snapshot, const ShopScreen& screen)
{
    const ScreenRect& area = layout::map;
    const ShopView& shop = *snapshot.shop;
    textIn(frame, area, 1, std::string{screen.selling ? "Merchant - selling" : "Merchant - buying"} + "   (your gold: "
        + std::to_string(snapshot.stats.gold) + ")", console::colour::white);
    std::vector<std::string> lines;
    if (screen.selling) {
        for (std::size_t i = 0; i < snapshot.inventory.size(); ++i) {
            const InventorySlotView& slot = snapshot.inventory[i];
            const int price = i < shop.sellPrices.size() ? shop.sellPrices[i] : 0;
            lines.push_back(std::string(1, slot.glyph) + " " + slot.name + (slot.quantity > 1 ? " x" + std::to_string(slot.quantity) : "")
                + "  -  " + (price > 0 ? std::to_string(price) + " gold" : "not wanted"));
        }
    }
    else {
        for (const ShopOfferView& offer : shop.offers) {
            lines.push_back(std::string(1, offer.glyph) + " " + offer.name + " (" + std::to_string(offer.quantity) + " left)  -  "
                + std::to_string(offer.price) + " gold");
        }
    }
    if (lines.empty()) {
        textIn(frame, area, 3, screen.selling ? "You have nothing to sell." : "The merchant has nothing left to sell.",
            console::colour::darkGrey);
    }
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const bool selected = static_cast<int>(i) == screen.cursor;
        textIn(frame, area, 3 + static_cast<int>(i), lines[i], selected ? console::colour::highlight : console::colour::white);
    }
    // The selected item's magic, in full.
    const std::size_t cursor = static_cast<std::size_t>(screen.cursor < 0 ? 0 : screen.cursor);
    const std::string description = screen.selling
        ? (cursor < snapshot.inventory.size() ? snapshot.inventory[cursor].description : std::string{})
        : (cursor < shop.offers.size() ? shop.offers[cursor].description : std::string{});
    if (!description.empty()) {
        textIn(frame, area, area.height - 3, description, console::colour::cyan);
    }
    textIn(frame, area, area.height - 1,
        std::string{"W/S: select  A/D: "} + (screen.selling ? "buy list" : "sell list") + "  E: "
            + (screen.selling ? "sell" : "buy") + "  Esc: leave",
        console::colour::darkGrey);
}

// The "Combat!" notice, centred on the top row of the map view while combat lasts.
void drawCombatBanner(console::ScreenBuffer& frame)
{
    constexpr std::string_view banner = "  Combat!  ";
    const ScreenRect& area = layout::map;
    const int left = area.left + (area.width - static_cast<int>(banner.size())) / 2;
    frame.text(left, area.top, banner, console::colour::combatBanner);
}

// The initiative order (the active combatant marked) and what is left of the turn.
int drawInitiative(console::ScreenBuffer& frame, const CombatView& combat, int row)
{
    const ScreenRect& area = layout::statsPanel;
    textIn(frame, area, row++, "Initiative (round " + std::to_string(combat.round) + ")", console::colour::darkGrey);
    const int lastRow = area.height - 6; // leave room for the turn line and the key hints
    for (const InitiativeView& entry : combat.order) {
        if (row >= lastRow) {
            textIn(frame, area, row++, "  ...", console::colour::darkGrey);
            break;
        }
        const bool active = entry.id == combat.activeId;
        const std::string line = (active ? "> " : "  ") + std::to_string(entry.total) + "  " + entry.name;
        textIn(frame, area, row++, line, active ? console::colour::yellow : console::colour::white);
    }
    if (combat.activeId == playerCombatant) {
        const std::string turn = "Move " + std::to_string(combat.movementLeft) + "  Action "
            + (combat.actionAvailable ? "yes" : "no") + "  Bonus " + (combat.bonusActionAvailable ? "yes" : "no");
        textIn(frame, area, row++, turn, console::colour::white);
    }
    if (combat.hidden) {
        textIn(frame, area, row++, "Hidden: next attack has adv.", console::colour::yellow);
    }
    return row;
}

// A pending ability score improvement: a hint, or (prompt open) the choices.
void drawAbilityPrompt(console::ScreenBuffer& frame, const PlayerStats& stats, const AbilityPrompt& prompt, int& row)
{
    const ScreenRect& area = layout::statsPanel;
    if (stats.pendingAbilityPoints == 0) {
        return;
    }
    if (!prompt.open) {
        textIn(frame, area, row++, "U: improve abilities (+" + std::to_string(stats.pendingAbilityPoints) + ")",
            console::colour::yellow);
        return;
    }
    constexpr const char* names[]{"STR", "DEX", "CON", "INT", "WIS", "CHA"};
    const int scores[]{stats.abilities.strength, stats.abilities.dexterity, stats.abilities.constitution,
        stats.abilities.intelligence, stats.abilities.wisdom, stats.abilities.charisma};
    const char* how = stats.pendingAbilityPoints >= 2
        ? (prompt.firstPick < 0 ? "Pick 2 (same twice: +2)" : "Pick 1 more")
        : "Pick 1 for +1";
    textIn(frame, area, row++, std::string{how} + "  U: later", console::colour::yellow);
    for (int i = 0; i < 6; i += 3) {
        std::string line;
        for (int j = i; j < i + 3; ++j) {
            line += std::to_string(j + 1) + " " + names[j] + " " + std::to_string(scores[j])
                + (j == prompt.firstPick ? "* " : "  ");
        }
        textIn(frame, area, row++, line, console::colour::white);
    }
}

// A Fighting Style still to choose: a hint, or (prompt open) the styles on offer.
void drawFightingStylePrompt(console::ScreenBuffer& frame, const PlayerStats& stats, const AbilityPrompt& prompt, int& row)
{
    const ScreenRect& area = layout::statsPanel;
    if (!stats.choosingFightingStyle) {
        return;
    }
    if (!prompt.styleOpen) {
        textIn(frame, area, row++, "Y: choose a fighting style", console::colour::yellow);
        return;
    }
    textIn(frame, area, row++, "Fighting style  Y: later", console::colour::yellow);
    const std::span<const FightingStyleOption> styles = fightingStyles();
    for (std::size_t i = 0; i < styles.size(); ++i) {
        textIn(frame, area, row++, std::to_string(i + 1) + " " + std::string{styles[i].name}, console::colour::white);
    }
}

void drawStats(console::ScreenBuffer& frame, const Snapshot& snapshot, const AbilityPrompt& prompt)
{
    const PlayerStats& stats = snapshot.stats;
    const bool paused = snapshot.paused;
    const ScreenRect& area = layout::statsPanel;
    const WORD label = console::colour::darkGrey;
    const WORD value = console::colour::white;
    int row = 0;

    if (!stats.className.empty()) {
        textIn(frame, area, row++, stats.raceName + " " + stats.className, console::colour::yellow);
    }
    textIn(frame, area, row++, "HP    " + std::to_string(stats.hp) + " / " + std::to_string(stats.maxHp), value);
    textIn(frame, area, row++, "AC    " + std::to_string(stats.armourClass), value);
    textIn(frame, area, row++, "Level " + std::to_string(stats.level), value);
    textIn(frame, area, row++,
        "XP    " + std::to_string(stats.xp) + (stats.xpToNextLevel > 0 ? " (next +" + std::to_string(stats.xpToNextLevel) + ")" : ""),
        value);
    textIn(frame, area, row++,
        "HD    " + std::to_string(stats.hitDice) + " / " + std::to_string(stats.hitDiceMax)
            + (stats.shortRestAvailable ? "  (R: rest)" : ""),
        value);
    for (const LimitedResource& resource : stats.resources) {
        textIn(frame, area, row++, resource.name + " " + std::to_string(resource.uses) + "/" + std::to_string(resource.maximum), value);
    }
    if (snapshot.spellcasting) {
        textIn(frame, area, row++,
            std::string{"C: spells"} + (snapshot.spellcasting->turnUndead ? "  T: turn undead" : ""), console::colour::cyan);
    }
    textIn(frame, area, row++, "Depth " + std::to_string(stats.depth), value);
    textIn(frame, area, row++, "Gold  " + std::to_string(stats.gold), value);
    drawAbilityPrompt(frame, stats, prompt, row);
    drawFightingStylePrompt(frame, stats, prompt, row);
    if (!stats.fightingStyle.empty()) {
        textIn(frame, area, row++, "Style " + stats.fightingStyle, value);
    }
    ++row;

    textIn(frame, area, row++, "Equipment", label);
    for (const EquippedItem& item : stats.equipment) {
        std::string line = item.slot + ":";
        line.resize(11, ' ');
        line += item.item.empty() ? "-" : item.item;
        textIn(frame, area, row++, line, value);
    }
    if (snapshot.combat) {
        ++row;
        drawInitiative(frame, *snapshot.combat, row);
    }

    // Key hint, at the foot of the panel.
    if (paused) {
        textIn(frame, area, area.height - 2, "PAUSED", console::colour::yellow);
        textIn(frame, area, area.height - 1, "P: resume  Esc: quit", label);
    }
    else if (snapshot.targeting) {
        textIn(frame, area, area.height - 3, "Aiming " + snapshot.targeting->action, console::colour::yellow);
        textIn(frame, area, area.height - 2, "Tab/Shift+Tab: next/prev", label);
        textIn(frame, area, area.height - 1, "Enter: confirm  Esc: cancel", label);
    }
    else if (snapshot.mode == GameMode::Merchant) {
        textIn(frame, area, area.height - 2, "Trading with the merchant", label);
        textIn(frame, area, area.height - 1, "Esc: leave", label);
    }
    else if (snapshot.mode == GameMode::Combat) {
        const bool secondWind = std::any_of(stats.resources.begin(), stats.resources.end(),
            [](const LimitedResource& resource) { return resource.id == "second_wind"; });
        const bool actionSurge = std::any_of(stats.resources.begin(), stats.resources.end(),
            [](const LimitedResource& resource) { return resource.id == "action_surge"; });
        if (secondWind || actionSurge) {
            textIn(frame, area, area.height - 5,
                std::string{secondWind ? "H: 2nd wind  " : ""} + (actionSurge ? "Q: action surge" : ""), label);
        }
        textIn(frame, area, area.height - 4, "WASD: step / bump to attack", label);
        textIn(frame, area, area.height - 3, "F: attack B: off hand Spc: end", label);
        textIn(frame, area, area.height - 2, "G: get I: inv K: hide J: dash", label);
        textIn(frame, area, area.height - 1, "P: pause  Esc: quit", label);
    }
    else {
        textIn(frame, area, area.height - 4, ">: descend (on the stairs)", label);
        textIn(frame, area, area.height - 3, "WASD: move (2 keys: diagonal)", label);
        textIn(frame, area, area.height - 2, "G: pick up  I: inventory", label);
        textIn(frame, area, area.height - 1, "P: pause  Esc: quit", label);
    }
}

void drawLog(console::ScreenBuffer& frame, const std::vector<std::string>& messages)
{
    const ScreenRect& area = layout::messageLog;
    const std::vector<std::string> shown = recentMessages(messages, area.height);
    // Newest at the bottom: the last line shown sits on the area's last row.
    const int firstRow = area.height - static_cast<int>(shown.size());
    for (std::size_t i = 0; i < shown.size(); ++i) {
        textIn(frame, area, firstRow + static_cast<int>(i), shown[i], console::colour::white);
    }
}

// The death screen (permadeath): who killed you and how deep you got, over the last messages.
void drawDeathScreen(console::ScreenBuffer& frame, const Snapshot& snapshot, const std::vector<std::string>& messages)
{
    const ScreenRect& screen = layout::screen;
    const auto centred = [&](int row, std::string_view line, WORD attributes) {
        frame.text((screen.width - static_cast<int>(line.size())) / 2, row, line, attributes);
    };
    const int middle = screen.height / 2;
    centred(middle - 4, "  YOU HAVE DIED  ", console::colour::combatBanner);
    centred(middle - 2, "Killed by the " + snapshot.killer + " on depth " + std::to_string(snapshot.stats.depth) + ".",
        console::colour::white);
    centred(middle - 1, "Level " + std::to_string(snapshot.stats.level) + "   Gold " + std::to_string(snapshot.stats.gold),
        console::colour::grey);
    if (snapshot.seed) {
        centred(middle, "Seed " + std::to_string(*snapshot.seed), console::colour::darkGrey);
    }
    centred(middle + 2, "Your run is in the graveyard.   Esc: back to the title", console::colour::darkGrey);
    drawLog(frame, messages);
}

} // namespace

void drawGame(console::ScreenBuffer& frame, const Snapshot& snapshot, const std::vector<std::string>& messages,
    const InventoryScreen& inventory, const ShopScreen& shop, const AbilityPrompt& abilityPrompt,
    const SpellMenu& spellMenu)
{
    frame.clear();
    if (snapshot.mode == GameMode::Dead) {
        drawDeathScreen(frame, snapshot, messages);
        return;
    }
    if (snapshot.mode == GameMode::Merchant && snapshot.shop) {
        drawShop(frame, snapshot, shop);
    }
    else if (inventory.open) {
        drawInventory(frame, snapshot, inventory);
    }
    else if (spellMenu.open && snapshot.spellcasting && !snapshot.targeting) {
        drawSpellMenu(frame, snapshot, spellMenu);
    }
    else {
        drawMap(frame, snapshot);
    }
    if (snapshot.mode == GameMode::Combat) {
        drawCombatBanner(frame);
    }
    drawDividers(frame);
    drawStats(frame, snapshot, abilityPrompt);
    drawLog(frame, messages);
}

} // namespace dungeon::view
