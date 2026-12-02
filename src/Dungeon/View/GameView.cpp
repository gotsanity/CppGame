#include "View/GameView.h"

#include "Display/ScreenLayout.h"
#include "Display/Viewport.h"

#include <cstddef>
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
            frame.put(area.left + column, area.top + row, glyphFor(tile), attributes);
        }
    }
    for (const MonsterView& monster : snapshot.monsters) {
        const Position square = view.toScreen(monster.position);
        if (square.x >= 0 && square.y >= 0 && square.x < area.width && square.y < area.height) {
            frame.put(area.left + square.x, area.top + square.y, static_cast<wchar_t>(monster.glyph), console::colour::red);
        }
    }
    const Position player = view.toScreen(snapshot.playerPosition);
    frame.put(area.left + player.x, area.top + player.y, L'@', console::colour::yellow);
}

// The "Combat!" notice, centred on the top row of the map view while combat lasts.
void drawCombatBanner(console::ScreenBuffer& frame)
{
    constexpr std::string_view banner = "  Combat!  ";
    const ScreenRect& area = layout::map;
    const int left = area.left + (area.width - static_cast<int>(banner.size())) / 2;
    frame.text(left, area.top, banner, console::colour::combatBanner);
}

void drawStats(console::ScreenBuffer& frame, const PlayerStats& stats, bool paused)
{
    const ScreenRect& area = layout::statsPanel;
    const WORD label = console::colour::darkGrey;
    const WORD value = console::colour::white;
    int row = 0;

    textIn(frame, area, row++, "HP    " + std::to_string(stats.hp) + " / " + std::to_string(stats.maxHp), value);
    textIn(frame, area, row++, "AC    " + std::to_string(stats.armourClass), value);
    textIn(frame, area, row++, "Level " + std::to_string(stats.level), value);
    textIn(frame, area, row++, "XP    " + std::to_string(stats.xp), value);
    textIn(frame, area, row++, "Depth " + std::to_string(stats.depth), value);
    textIn(frame, area, row++, "Gold  " + std::to_string(stats.gold), value);
    ++row;

    textIn(frame, area, row++, "Equipment", label);
    for (const EquippedItem& item : stats.equipment) {
        std::string line = item.slot + ":";
        line.resize(11, ' ');
        line += item.item.empty() ? "-" : item.item;
        textIn(frame, area, row++, line, value);
    }

    // Key hint, at the foot of the panel.
    if (paused) {
        textIn(frame, area, area.height - 2, "PAUSED", console::colour::yellow);
        textIn(frame, area, area.height - 1, "P: resume  Esc: quit", label);
    }
    else {
        textIn(frame, area, area.height - 3, ">: descend (on the stairs)", label);
        textIn(frame, area, area.height - 2, "WASD: move (2 keys: diagonal)", label);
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

} // namespace

void drawGame(console::ScreenBuffer& frame, const Snapshot& snapshot, const std::vector<std::string>& messages)
{
    frame.clear();
    drawMap(frame, snapshot);
    if (snapshot.mode == GameMode::Combat) {
        drawCombatBanner(frame);
    }
    drawDividers(frame);
    drawStats(frame, snapshot.stats, snapshot.paused);
    drawLog(frame, messages);
}

} // namespace dungeon::view
