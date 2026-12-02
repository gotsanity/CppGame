#include "View/GameView.h"

#include <algorithm>
#include <cstddef>

namespace dungeon::view {

namespace {

constexpr int mapLeft = 1;
constexpr int mapTop = 1;
constexpr int logLines = 5;

wchar_t glyphFor(Tile tile)
{
    switch (tile) {
    case Tile::Wall: return L'#';
    case Tile::Floor: return L'.';
    case Tile::DownStair: return L'>';
    }
    return L'?';
}

void drawMap(console::ScreenBuffer& frame, const Snapshot& snapshot)
{
    const Floor& floor = snapshot.floor;
    for (int y = 0; y < floor.height(); ++y) {
        for (int x = 0; x < floor.width(); ++x) {
            const Tile tile = floor.tileAt({x, y});
            const WORD attributes = tile == Tile::Wall ? console::colour::grey : console::colour::darkGrey;
            frame.put(mapLeft + x, mapTop + y, glyphFor(tile), attributes);
        }
    }
    frame.put(mapLeft + snapshot.playerPosition.x, mapTop + snapshot.playerPosition.y, L'@', console::colour::yellow);
}

void drawLog(console::ScreenBuffer& frame, const std::vector<std::string>& messages)
{
    const std::size_t shown = std::min<std::size_t>(messages.size(), logLines);
    const int top = frame.height() - logLines;
    for (std::size_t i = 0; i < shown; ++i) {
        const std::string& line = messages[messages.size() - shown + i];
        frame.text(1, top + static_cast<int>(i), line, console::colour::white);
    }
}

} // namespace

void drawGame(console::ScreenBuffer& frame, const Snapshot& snapshot, const std::vector<std::string>& messages)
{
    frame.clear();
    drawMap(frame, snapshot);
    drawLog(frame, messages);
    frame.text(1, frame.height() - logLines - 1, snapshot.paused ? "PAUSED - P: resume   Esc: quit" : "WASD: move (two keys: diagonal)   P: pause   Esc: quit", console::colour::darkGrey);
}

} // namespace dungeon::view
