#pragma once

#include <windows.h>

#include <string_view>
#include <vector>

namespace dungeon::console {

// Console colour attributes (foreground | background) used by the views.
namespace colour {
inline constexpr WORD grey = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
inline constexpr WORD white = grey | FOREGROUND_INTENSITY;
inline constexpr WORD darkGrey = FOREGROUND_INTENSITY;
inline constexpr WORD yellow = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
inline constexpr WORD red = FOREGROUND_RED | FOREGROUND_INTENSITY;
inline constexpr WORD cyan = FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
inline constexpr WORD highlight = BACKGROUND_RED | BACKGROUND_GREEN | BACKGROUND_BLUE; // black on grey
inline constexpr WORD combatBanner = grey | FOREGROUND_INTENSITY | BACKGROUND_RED;
inline constexpr WORD target = BACKGROUND_RED | BACKGROUND_GREEN | BACKGROUND_INTENSITY; // black on yellow
inline constexpr WORD areaPreview = white | BACKGROUND_RED; // an area effect would reach this square
} // namespace colour

// An off-screen grid of characters and colour attributes. A whole frame is drawn here,
// then handed to ConsoleRenderer::present, which writes it to the console in one call.
class ScreenBuffer {
public:
    ScreenBuffer(int width, int height);

    int width() const { return width_; }
    int height() const { return height_; }

    void clear();
    void put(int x, int y, wchar_t glyph, WORD attributes = colour::grey);
    void text(int x, int y, std::string_view line, WORD attributes = colour::grey);

    const CHAR_INFO* data() const { return cells_.data(); }

private:
    int width_;
    int height_;
    std::vector<CHAR_INFO> cells_;
};

} // namespace dungeon::console
