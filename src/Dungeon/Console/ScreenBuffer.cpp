#include "Console/ScreenBuffer.h"

#include <algorithm>
#include <cstddef>

namespace dungeon::console {

namespace {

CHAR_INFO blankCell()
{
    CHAR_INFO cell{};
    cell.Char.UnicodeChar = L' ';
    cell.Attributes = colour::grey;
    return cell;
}

} // namespace

ScreenBuffer::ScreenBuffer(int width, int height)
    : width_{width}
    , height_{height}
    , cells_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), blankCell())
{
}

void ScreenBuffer::clear()
{
    std::fill(cells_.begin(), cells_.end(), blankCell());
}

void ScreenBuffer::put(int x, int y, wchar_t glyph, WORD attributes)
{
    if (x < 0 || y < 0 || x >= width_ || y >= height_) {
        return;
    }
    CHAR_INFO& cell = cells_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)];
    cell.Char.UnicodeChar = glyph;
    cell.Attributes = attributes;
}

void ScreenBuffer::text(int x, int y, std::string_view line, WORD attributes)
{
    for (char c : line) {
        put(x++, y, static_cast<wchar_t>(static_cast<unsigned char>(c)), attributes);
    }
}

} // namespace dungeon::console
